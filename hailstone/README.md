# MQ2Rez for Hailstone

Builds `../MQ2Rez.cpp` as a compiled plugin for the [Hailstone client](https://github.com/projecthailstone/hailstone-client) (plugin ABI 4). Windows x64 only.

| File | What it is |
|---|---|
| `MQCompat.h` | The part of MacroQuest's API that MQ2Rez uses, over Hailstone's plugin SDK |
| `Exports.h` | The plugin's exports, and the settings window |
| `CMakeLists.txt` | The build. Fetches Dear ImGui, the client's version, for the settings window |

The MacroQuest build is unchanged: everything here is behind `HAILSTONE_BUILD`.

## Build

From a Visual Studio x64 developer prompt in the MQ2Rez folder, with `hailstone-client` cloned beside it (else pass `-DHAILSTONE_DIR=<path>`):

```bat
cmake -S hailstone -B hailstone/build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build hailstone/build
cmake --install hailstone/build --prefix <the folder with hailstone.exe>
```

The last step copies `MQ2Rez.dll` to `plugins/`. Hailstone loads it by itself with `plugins.autoload = *` (the default), or with `/plugin MQ2Rez load`. A server's `hailstone.cfg` may refuse it. Each character's settings are in `plugins/MQ2Rez/<server>_<character>.ini`.

## Differences from MacroQuest

- `/rez ui` opens and closes a window of its own: there is no `/mqsettings`.
- Voice notify plays `/beep` when you die: the client has no voice macros.
- Safe Mode knows a guild or fellowship member only while they are in your zone. Group and raid members are known anywhere.
