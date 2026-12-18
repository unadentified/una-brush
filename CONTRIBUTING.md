# Contributing

Small, focused changes are welcome. The build and the tests are the documentation's source
of truth, so run the checks before opening a pull request.

## Build and test

Clone the SDK beside the repository and point `UNA_SDK` at it; the simulator and the watch
build both stop when it is unset.

```bash
git clone --depth 1 https://github.com/UNAWatch/una-sdk.git
git -C una-sdk submodule update --init --depth 1 ThirdParty/lvgl
export UNA_SDK="$PWD/una-sdk"
```

There are three checks. The first needs no SDK; the second needs SDL2, or the `una-sim`
container; the third needs the arm compiler.

```bash
bash tools/test-all.sh                 # five host suites, 751 assertions
bash tools/sim-test.sh                 # six scripted sessions, 66 assertions
bash tools/build-all.sh                # the arm .uapp in app/Output/
```

Where SDL2 is not installed, run the simulator script in the container with this repository
and the SDK mounted at the same paths:

```bash
docker run --rm -u "$(id -u):$(id -g)" -e HOME=/tmp -e UNA_SDK=/sdk \
    -v "$PWD:/work" -v "$PWD/una-sdk:/sdk:ro" -w /work una-sim \
    bash -c 'rm -rf app/Software/simulator/build && bash tools/sim-test.sh'
```

`tools/sim-test.sh` also refreshes the four screenshots in `docs/screens/` and prints the
per-script assertion count. The expected last line is
`SIM TESTS OK (6 scripts, 66 assertions)`. The full commands for each layer are in
[README.md](README.md#tests); the layers are also described in
[app/ARCHITECTURE.md](app/ARCHITECTURE.md#tests).

## Rules the code keeps

- **`Libs` stays portable.** `BrushTimer.hpp`, `Session.hpp`, `Streak.hpp`, `Csv.hpp`,
  `Faces.hpp` and `Messages.hpp` carry no screen and no storage code. SDK types belong in
  `Service.hpp`, `Service.cpp` and the two `*FileDevice` adapters. The host suite compiles
  the engine sources on their own, which is what keeps this true.
- **Messages are bytes.** Every field is a fixed-width integer or a fixed array, the
  struct is packed to 4 bytes and asserted at 216 bytes or less, and every id in
  `Messages.hpp` is unique. Add an id; never reuse one.
- **The GUI has no clock and no storage.** If a face needs a figure the snapshot does not
  carry, add a field to `State` and fill it in `Service::pushState`. A face that writes a
  file belongs in the service.
- **Device text is ASCII.** The generated faces carry ASCII only: `0x30` to `0x3A` on the
  72 px countdown, `0x20` to `0x7E` on the other two. Anything else has no glyph. Marks
  such as the check, the chevron and the dash are drawn shapes, not characters.
- **Text fits the circle.** Every block stays inside radius 96 at its band, and no glyph
  may reach the ring's inner edge at 97. Run
  `python3 app/Tests/Sim/check-circles.py docs/screens/*.png` after a layout change.
- **No network.** The app has none, and a change that adds one is a different product.
- **Add a test with the behaviour.** A fix without an assertion that would have failed
  before it is a fix nobody can check later.

## Generated files

The font faces in `app/Software/Apps/LVGL-GUI/assets/fonts/` are generated from
`assets/assets.json` by the SDK's `lvgl_assets.py`; the `.c` files are committed so a build
needs no Node.js. Change the JSON and regenerate; never edit a generated face by hand.

The screenshots in `docs/screens/` are written by `tools/sim-test.sh` from the scripts in
`app/Tests/Sim/`. Change the script or the screen, then rerun the suite; do not retouch a
PNG.

## Commits and pull requests

- Keep commits small and say what changed; a reviewer should be able to read one commit
  without holding the whole branch in mind.
- Leave the checks green. A pull request that skipped a layer says which and why.
- Do not commit build output, `.uapp` files, `.elf` files, `.map` files or `.sim-out/`.
  `.gitignore` covers them.
- Do not commit secrets, tokens, credentials or private keys. Nothing in the app needs
  one.
- If the change touches the screen, say what it looks like at 30 px and what it costs on
  the ring.

Documentation uses British spelling and plain sentences. A screen name is `Menu`, not
`Export`; the export is an action on that face.

## Reporting

Bugs and feature requests go through the issue templates. A security problem is not a
public issue: report it privately to the maintainer rather than in the tracker.
