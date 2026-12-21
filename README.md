# ROM patches for the Xiaomi Pad 8 Pro (piano)

| | |
| --- | --- |
| Path | `device/xiaomi/piano-patches` |
| Audio dependency | Required for the Global Xiaomi HAL with source PAL |

`vendorsetup.sh` applies `patches/<project>/*.patch` when `build/envsetup.sh` is sourced (`/` in the project path is written `_`).

| Patch | What |
| --- | --- |
| Window caption | Three-dot desktop caption |
| Audio init | Stock audio init scripts |
| PAL | Xiaomi additions for the FourSemi speakers, sound leak protection |
| Display | Xiaomi panel sizes in tenths of a millimetre (tiny camera UI) |
| Setup wizard | Rotates on tablets |
| Face unlock | Enrollment rotates, preview keeps its aspect ratio |
| `launcher/` | `NexusLauncherPiano` with `vendor/gms` |

## Verifying the PAL patches

From the ROM root, run these checks before building Piano. The series test
uses a temporary clone of PAL at HEAD. Set PAL_REF to the upstream revision
if your checkout has local commits. The host test needs a C++17 compiler.

```sh
p=device/xiaomi/piano-patches
pal=hardware/qcom-caf/sm8750/audio/pal
PAL_SRC="$PWD/$pal" python3 "$p/tests/test_series.py"
bash "$p/patches/apply-patches.sh" piano-patches "$p/patches" &&
    bash "$p/tests/test_foursemi.sh" "$pal"
```

The installer checks each project separately. It can finish a partially
applied series and keeps the real Git index intact. If a project conflicts,
inspect its local changes before retrying. Earlier projects may already
have been updated.
