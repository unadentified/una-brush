#!/usr/bin/env python3
"""Iteration gate for Brush (UNA Watch, 240x240, visible round glass Ø216, content r=96).

Two jobs, both stdlib-only:

  check   measure every rendered frame: ink beyond the Ø216 visible glass (hard fail),
          colours outside the 4 hardware levels, contrast (delegated to
          tools/designcheck.py, copied from the Fahrplan app), ink extents.
  judge   send the measured frames + an intent statement to the vision judge
          (gemini-3-flash-preview by default, a different model family from the
          implementer) and turn its scores into a gated decision:
          accept / reject / unsure / stop_plateau / stop_max.

The rubric lives in docs/ITERATION-RUBRIC.md; the thresholds below are its
machine copy. Change both in the same commit or not at all.

Exit codes for `judge`: 0 accept, 10 reject, 11 unsure, 12 stop_plateau,
13 stop_max, 2 infrastructure error (no verdict written).
"""

from __future__ import annotations

import argparse
import base64
import contextlib
import glob
import hashlib
import io
import json
import os
import subprocess
import sys
import time
import urllib.error
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TOOLS = ROOT / "tools"
ITER_DIR = ROOT / "docs" / "iterations"
sys.path.insert(0, str(TOOLS))
import designcheck as dc  # noqa: E402

# --- frozen rubric numbers (keep in step with docs/ITERATION-RUBRIC.md) ------
WEIGHTS = {
    "legibility": 0.20,
    "states": 0.20,
    "flow": 0.20,
    "consistency": 0.15,
    "likability": 0.25,
}
CRITERIA = {
    "legibility": (
        "Every label, number and glyph is fully visible inside the r=96 content "
        "circle and fits its slot: no clipped, truncated or edge-cut words; the "
        "timer digits stay the dominant element; supporting text still reads at a "
        "glance (contrast measured, >= 4.5:1 target for text)."
    ),
    "states": (
        "Each face states its real state honestly: untouched Today vs brushed "
        "today vs streak zero, running vs paused vs just-ended, empty Week vs "
        "marked days, export ok vs failed vs pending; no placeholder shown as "
        "data; a 0-second session is not a brush; a running session is visible "
        "wherever it matters; docs/README agree with behaviour."
    ),
    "flow": (
        "Tasks are reachable in the fewest presses with the four buttons and the "
        "screen says what the buttons do: start, pause/resume, end (hold), adjust "
        "time, export, leave. No dead end, no unreachable state, no gesture the "
        "wearer has to guess; SELECT on a face does only what that face shows."
    ),
    "consistency": (
        "One design language across every face: palette roles (background, muted, "
        "text, accent), 4-level depth hierarchy, type scale, pager dots and "
        "chevrons, ring semantics, spacing and corner rhythm, as in docs/design.md "
        "and the latest una-watch-design learnings."
    ),
    "likability": (
        "The app a wearer would choose to keep: calm, warm and encouraging "
        "without being cute; every empty, first-run, done and error state leaves "
        "a good feeling and a clear next step; balanced composition, rewarding "
        "progress and streak feedback, personality in the copy, no clutter, no "
        "leftovers, no stale or unfinished detail; the walk reads as one coherent "
        "product."
    ),
}
MIN_CRITERION = 4
MIN_WEIGHTED = 4.2
MIN_CONFIDENCE = 0.8
MAX_ITERATIONS = 4
PLATEAU_STEP = 0.2
DEFAULT_MODEL = "gemini-3-flash-preview"
JUDGE_MAX_TOKENS = 8000
DESIGNCHECK = TOOLS / "designcheck.py"


# --- frames ------------------------------------------------------------------
def rel(p: Path) -> str:
    try:
        return str(p.relative_to(ROOT))
    except ValueError:
        return str(p)


def default_frames() -> list[Path]:
    """Every distinct 240x240 frame under .sim-out (all faces and states)."""
    sim_out = ROOT / ".sim-out"
    seen, out = set(), []
    for p in sorted(sim_out.rglob("*.png")):
        try:
            h = hashlib.sha256(p.read_bytes()).hexdigest()
        except OSError:
            continue
        if h not in seen:
            seen.add(h)
            out.append(p)
    return out


def measure_frame(path: Path) -> dict:
    """Geometry from the frame itself. Assumes designcheck's 240x240 contract."""
    w, h, rows = dc.decode_png(path)
    if (w, h) != (dc.W, dc.H):
        raise dc.NotAFrame(f"{path}: {w}x{h}, not a 240x240 frame")
    counts: dict[tuple, int] = {}
    for y in range(h):
        for x in range(w):
            c = dc.px(rows, x, y)
            counts[c] = counts.get(c, 0) + 1
    bg = max(counts.items(), key=lambda kv: kv[1])[0]
    under = rim = 0
    rmax = 0.0
    ink_x: list[int] = []
    ink_y: list[int] = []
    for y in range(h):
        dy = y + 0.5 - h / 2
        for x in range(w):
            c = dc.px(rows, x, y)
            if c == bg:
                continue
            ink_x.append(x)
            ink_y.append(y)
            dx = x + 0.5 - w / 2
            rr = (dx * dx + dy * dy) ** 0.5
            if rr > rmax:
                rmax = rr
            if rr > dc.GLASS_RADIUS:
                under += 1
            elif rr > dc.RADIUS:
                rim += 1
    issues = []
    # designcheck prints its fails/warns; capture them instead of reimplementing
    buf = io.StringIO()
    with contextlib.redirect_stdout(buf):
        try:
            dc.check(str(path), verbose=False)
        except dc.NotAFrame as exc:
            issues.append(f"not a frame: {exc}")
    fails = [ln.strip()[6:] for ln in buf.getvalue().splitlines() if "FAIL  " in ln]
    return {
        "frame": rel(path),
        "under_bezel_px": under,
        "rim_band_px": rim,
        "rmax": round(rmax, 1),
        "ink_bbox": [min(ink_x), max(ink_x), min(ink_y), max(ink_y)] if ink_x else None,
        "designcheck_fails": fails,
    }


def collect(frames: list[Path]) -> dict:
    if not frames:
        return {"hard_ok": False, "hard_problems": ["no frames found under .sim-out"], "frames": []}
    measured = []
    hard_problems = []
    for p in frames:
        try:
            m = measure_frame(p)
        except Exception as exc:  # a broken frame is itself a failure
            hard_problems.append(f"{p.name}: {exc}")
            continue
        measured.append(m)
        if m["under_bezel_px"]:
            hard_problems.append(
                f"{m['frame']}: {m['under_bezel_px']} px outside the Ø216 visible glass (to r={m['rmax']})"
            )
        for f in m["designcheck_fails"]:
            hard_problems.append(f"{m['frame']}: {f}")
    return {"hard_ok": not hard_problems, "hard_problems": hard_problems, "frames": measured}


# --- gateway -----------------------------------------------------------------
def _read_env_file(path: Path, names: list[str]) -> dict:
    out = {}
    try:
        for line in path.read_text().splitlines():
            line = line.strip()
            if not line or line.startswith("#") or "=" not in line:
                continue
            k, v = line.split("=", 1)
            if k.strip() in names:
                out[k.strip()] = v.strip().strip('"').strip("'")
    except OSError:
        pass
    return out


def _api_key() -> str:
    names = ["OG_JUDGE_API_KEY", "RESPAN_GATEWAY_KEY", "HERMES_CUSTOM_GATEWAY_RESPAN_AI_BA3B62B6_API_KEY"]
    for n in names:
        if os.environ.get(n):
            return os.environ[n]
    for env_path in (Path.home() / ".hermes" / ".env", ROOT / ".env"):
        found = _read_env_file(env_path, names)
        for n in names:
            if found.get(n):
                return found[n]
    raise SystemExit("iterate.py: no gateway key (set OG_JUDGE_API_KEY or RESPAN_GATEWAY_KEY)")


def _judge_model() -> str:
    model = os.environ.get("OG_JUDGE_MODEL", DEFAULT_MODEL)
    # The judge must not be the implementer's model family (self-preference bias).
    if "deepseek" in model.lower():
        raise SystemExit(f"iterate.py: refusing judge model {model!r} — same family as the implementer")
    return model


def judge_call(prompt: str, images: list[tuple[str, Path]], model: str) -> tuple[dict, dict]:
    base = os.environ.get("OG_JUDGE_BASE_URL", "http://127.0.0.1:8080/v1").rstrip("/")
    content = [{"type": "text", "text": prompt}]
    for label, path in images:
        content.append({"type": "text", "text": f"Frame {label}:"})
        b64 = base64.b64encode(path.read_bytes()).decode()
        content.append({"type": "image_url", "image_url": {"url": f"data:image/png;base64,{b64}"}})
    body = {
        "model": model,
        "messages": [{"role": "user", "content": content}],
        "max_tokens": JUDGE_MAX_TOKENS,
        "temperature": 0,
        "response_format": {"type": "json_object"},
    }
    req = urllib.request.Request(
        base + "/chat/completions",
        data=json.dumps(body).encode(),
        headers={"Content-Type": "application/json", "Authorization": "Bearer " + _api_key()},
    )
    last = None
    for attempt in range(2):
        try:
            with urllib.request.urlopen(req, timeout=180) as resp:
                out = json.load(resp)
            break
        except (urllib.error.URLError, TimeoutError, ConnectionError) as exc:
            last = exc
            time.sleep(2 * (attempt + 1))
    else:
        raise SystemExit(f"iterate.py: judge call failed: {last}")
    msg = out["choices"][0]["message"]
    text = (msg.get("content") or "").strip()
    if text.startswith("```"):
        text = text.strip("`")
        text = text[text.find("{"):]
    try:
        parsed = json.loads(text)
    except json.JSONDecodeError as exc:
        raise SystemExit(f"iterate.py: judge returned non-JSON: {exc}: {text[:200]!r}")
    return parsed, out.get("usage", {})


def build_prompt(intent: str, metrics: dict) -> str:
    lines = []
    for k, w in WEIGHTS.items():
        lines.append(f"- {k} (weight {w:.2f}): {CRITERIA[k]}")
    frame_lines = []
    for f in metrics["frames"]:
        frame_lines.append(
            f"- {f['frame']}: ink reaches r={f['rmax']} (visible glass 108.0, content circle 96.0); "
            f"under_bezel_px={f['under_bezel_px']}; rim_band_px={f['rim_band_px']}; "
            f"ink_bbox={f['ink_bbox']}; designcheck_fails={f['designcheck_fails'] or 'none'}"
        )
    return f"""You are the design judge for Brush, a teeth-brushing timer app on the UNA Watch:
240x240 px panel, visible round glass Ø216 (radius 108), app content circle radius 96,
the ring band between them is r 97-104, 4 hardware levels per channel, four physical
buttons (L1 L2 R1 R2; short press and hold), no touch.
The implementer is a different model family; you judge, you do not edit.

The measurements below are computed from the PNGs and are authoritative — do not
argue with them, interpret them. Score the screen set on five criteria, 1 to 5
(5 = excellent, 4 = shippable, 3 = clear defect). A 4 requires no known issue on
that criterion. Use the whole walk as one product, not the best frame; where two
frames show the same screen at different moments, judge both the moment and the
continuity between them.

Criteria:
{chr(10).join(lines)}

The frames cover the app's faces and states as rendered by the simulator: the
Timer family (start, Prep count, running, paused, ended), Today, Week, Menu,
tutorial/first-run and the leave/export state. If a state the intent names is not
shown, treat it as unscored and say so rather than guessing.

Declared intent of this iteration (what the implementer says changed and why):
---
{intent.strip() or '(no intent file was written — treat that as a process defect)'}
---
Measured frames:
{chr(10).join(frame_lines)}

Return STRICT JSON only, no prose outside it:
{{
  "scores": {{"legibility": 1-5, "states": 1-5, "flow": 1-5, "consistency": 1-5, "likability": 1-5}},
  "confidence": 0.0-1.0,
  "intent_match": true/false,
  "verdict": "accept" | "reject" | "unsure",
  "top_issues": ["at most 3 specific, actionable fixes, each naming the screen and the exact change"],
  "reason": "1-2 sentences"
}}
Rules: accept only if every criterion is at least 4 and nothing in the measured
data is unexplained; if a measured defect exists, list it in top_issues and do not accept.
Be concrete: say 'Today: streak line reads 0-day, say Start a streak' not 'improve copy'.
Nothing outside r=96 except the ring (r 97-104) is content; anything past r=108 is hidden
by the bezel."""

# --- state / decisions -------------------------------------------------------
def read_history(exclude: int) -> list[dict]:
    hist = []
    if ITER_DIR.is_dir():
        for p in sorted(ITER_DIR.glob("*-judge.json")):
            try:
                n = int(p.name.split("-")[0])
            except ValueError:
                continue
            if n == exclude:
                continue
            try:
                hist.append(json.loads(p.read_text()))
            except (OSError, json.JSONDecodeError):
                pass
    return sorted(hist, key=lambda d: d.get("iteration", 0))


def decide(iteration: int, scores: dict, weighted: float, confidence: float,
           judge_verdict: str, hard_ok: bool) -> tuple[str, str]:
    """Gate the vision verdict. Returns (decision, reason)."""
    if not hard_ok:
        return "reject", "hard check failed (measurement, not judgement)"
    if (all(scores[k] >= MIN_CRITERION for k in WEIGHTS)
            and weighted >= MIN_WEIGHTED and confidence >= MIN_CONFIDENCE
            and judge_verdict != "reject"):
        return "accept", ""
    if judge_verdict == "reject" or min(scores.values()) <= 3:
        decision, why = "reject", "judge rejected or a criterion scored <= 3"
    else:
        decision, why = "unsure", "scores below the acceptance bar or confidence too low"
    hist = read_history(iteration)
    if iteration >= MAX_ITERATIONS:
        return "stop_max", f"Iteration {iteration} of {MAX_ITERATIONS} not accepted: {why}"
    if len(hist) >= 2:
        prev, prev2 = hist[-1], hist[-2]
        if (weighted - prev.get("weighted", 0) < PLATEAU_STEP
                and prev.get("weighted", 0) - prev2.get("weighted", 0) < PLATEAU_STEP):
            return "stop_plateau", (
                f"no gain for two iterations ({prev2.get('weighted')} -> "
                f"{prev.get('weighted')} -> {weighted}): stop and review with a human"
            )
    return decision, why


def cmd_check(args: argparse.Namespace) -> int:
    frames = [Path(p) for p in args.frames] if args.frames else default_frames()
    metrics = collect(frames)
    print(json.dumps(metrics, indent=2))
    return 0 if metrics["hard_ok"] else 1


def cmd_judge(args: argparse.Namespace) -> int:
    iteration = args.iteration
    frames = [Path(p) for p in args.frames] if args.frames else default_frames()
    metrics = collect(frames)
    intent_file = Path(args.intent) if args.intent else ITER_DIR / f"{iteration:02d}-intent.md"
    intent = intent_file.read_text() if intent_file.exists() else ""
    model = _judge_model()
    prompt = build_prompt(intent, metrics)
    images = [(rel(p), p) for p in frames]
    parsed, usage = judge_call(prompt, images, model)

    raw_scores = parsed.get("scores") or {}
    scores = {}
    for k in WEIGHTS:
        try:
            scores[k] = max(1, min(5, int(round(float(raw_scores.get(k, 1))))))
        except (TypeError, ValueError):
            scores[k] = 1
    weighted = round(sum(WEIGHTS[k] * scores[k] for k in WEIGHTS), 2)
    try:
        confidence = max(0.0, min(1.0, float(parsed.get("confidence", 0))))
    except (TypeError, ValueError):
        confidence = 0.0
    judge_verdict = str(parsed.get("verdict", "unsure")).lower()
    top_issues = [str(x)[:300] for x in (parsed.get("top_issues") or [])][:3]
    if metrics["hard_problems"]:
        top_issues = metrics["hard_problems"][:3] + top_issues[:3]
        top_issues = top_issues[:3]
    decision, why = decide(iteration, scores, weighted, confidence, judge_verdict, metrics["hard_ok"])

    receipt = {
        "iteration": iteration,
        "decision": decision,
        "stop_reason": why,
        "model": model,
        "timestamp": time.strftime("%Y-%m-%dT%H:%M:%S%z"),
        "strategy": "judge=gemini-3-flash-preview via respan gateway; implementer=unawatch deepseek; weights frozen",
        "hard_ok": metrics["hard_ok"],
        "hard_problems": metrics["hard_problems"],
        "frames": metrics["frames"],
        "scores": scores,
        "weights": WEIGHTS,
        "weighted": weighted,
        "confidence": confidence,
        "judge_verdict": judge_verdict,
        "intent_match": bool(parsed.get("intent_match", False)),
        "top_issues": top_issues,
        "reason": str(parsed.get("reason", ""))[:500],
        "usage": usage,
    }
    out = Path(args.out) if args.out else ITER_DIR / f"{iteration:02d}-judge.json"
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(receipt, indent=2) + "\n")
    print(f"decision={decision} weighted={weighted} scores={scores} confidence={confidence}")
    if why:
        print(f"reason: {why}")
    for i, issue in enumerate(top_issues, 1):
        print(f"  issue {i}: {issue}")
    print(f"wrote {out}")
    return {
        "accept": 0, "reject": 10, "unsure": 11, "stop_plateau": 12, "stop_max": 13,
    }[decision]


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    sub = ap.add_subparsers(dest="cmd", required=True)

    c = sub.add_parser("check", help="measure frames (no model call)")
    c.add_argument("--frames", nargs="*", help="explicit frame paths (default: the walk frames)")
    c.set_defaults(func=cmd_check)

    j = sub.add_parser("judge", help="judge the walk and write the gate receipt")
    j.add_argument("--iteration", type=int, required=True)
    j.add_argument("--intent", help="intent markdown (default docs/iterations/NN-intent.md)")
    j.add_argument("--frames", nargs="*", help="explicit frame paths (default: the walk frames)")
    j.add_argument("--out", help="receipt path (default docs/iterations/NN-judge.json)")
    j.set_defaults(func=cmd_judge)

    args = ap.parse_args()
    return args.func(args)


if __name__ == "__main__":
    sys.exit(main())
