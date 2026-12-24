# External code

These are copies of code by the same author. Its own repositories are private, so the build takes everything from here.

| Directory | Contents |
| --- | --- |
| `tirlarim-libs/` | The libraries `backtrace`, `logger`, `random`, `traitify` and `types`. vcpkg builds them with the overlay ports in `tirlarim-libs/ports/` |
| `cmake-helpers/` | The presets, the toolchains, the vcpkg triplets and the CMake modules |

Do not change the copies. Change the code in its own repository and run [`scripts/sync-external.sh`](../scripts/sync-external.sh), which replaces them. `REVISION` names the commit that a copy comes from. When a library needs another library, add it to the `vcpkg.json` of its port too.

The libraries have [the license of OpenHotline](../LICENSE.md). `cmake-helpers/` is in the public domain, see its [`LICENSE`](cmake-helpers/LICENSE).
