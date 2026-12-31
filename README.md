# Soggylib

a shared library for **Plants vs. Zombies 2** modding and library template (sorta) (64-bit ONLY!!!!!)

[SnowieLib](https://docs.google.com/document/d/19QHfOEH8m9cn9DTCF7gGqe-M2IGAHYiUU4wgd0guKf8/edit?tab=t.0#heading=h.7ifa0oiaoxmt) required because this dumbass uses slib when making this. (will move to regular libPvZ2.so later)
and **NOT COMPATIBLE WITH CHAIRLIB**

---

# Target

PvZ2 **9.6.1** (ARM64)

Got a different version? Cool. Update `offsets.h` yourself. good luck

---

# Features

- **Full lawn (wide view)** toggle in Settings - Change view angle.
- Hide worldmap path (this is hell for me) - overwrite `m_unlockedNarrationID` (because I can't register new field) to hide the path (m_parentEvent)
```json
"m_parentEvent": "egypt_10",
"m_unlockedNarrationID": "egypt_10",
```
- Build date in build version tab in setting
- Animated main menu (template available)
- Sandbox
- Crash ~~gaurd~~ notifier (show how soggy crashes your game)

---

# Sandbox
You need to install SANDBOX.rton in `packages/LEVELS` in your obb, then open it from Settings - Sandbox

The level uses a custom zombie called `blank` so it never ends. Your obb needs that zombie too

Some sandbox settings

```json
"aliases": [
	"Sandbox"
],
"objclass": "SandboxModuleProps",
"objdata": {
	"MadeBySoggy": true,
	"UnlockedPlantsOnly": true,
	"UnlockedZombiesOnly": true
}
```

- `UnlockedPlantsOnly` - only show plants you own
- `UnlockedZombiesOnly` - only show zombies you've already seen
- `MadeBySoggy` - does nothing

---

# Usage

1. Yeet `libSoggy.so` into your APK's `lib/arm64-v8a/` folder
2. Paste this code in `smali_classes2\com\popcap\PvZ2\PvZ2GameActivity`
   ```
   const-string v0, "Soggy"
   .line 57
    invoke-static {v0}, Ljava/lang/System;->loadLibrary(Ljava/lang/String;)V
   ```

---

# Build

## Uses **CMake**. (Surprise hah.)

Edit `NDK_PATH` at the top if your NDK isn't at `C:/Android/ndk` and run `build.bat`

Sandbox isn't in the source yet, get the lib with it from [Releases](https://github.com/PvZ2-Libberals/SoggyLib/releases)

need:

- Android NDK **r25+**
- CMake **3.18+**
- Ninja
- ccache

output: `output/libSoggy.so`

---

# Logging with ADB

## USB device

```bash
adb logcat -s Soggy:* crash_dump:*
```

## network emulator (this works with wireless debugging)

```bash
adb connect <emulator-ip>:<port>
adb logcat -s Soggy:*
```

emulator ports:
```
MuMu : 7555
BlueStacks 5 : 5555
LDPlayer : 5555
Android Studio AVD : 5555
```

---

# To-do list

## Sandbox

- [ ] Preparing source code

---

# Credits

- **[And64InlineHook](https://github.com/rprop/and64inlinehook)** - Rprop
- **[Blazey's Example Mod](https://github.com/BlazeyLol/PVZ2ExpansionMod)** - Original repo for 9.6.1 libbing
- **[Plants vs Zombie discord (not official one)](https://discord.gg/pvz)** - Awesome community
- **[Original Full lawn tab](https://github.com/CongJian833/PvZ2-LawnZoomTab)** - Original repo for full lawn from 9.8.1 [video](https://www.bilibili.com/video/BV1iNbX6DEy7/)
- **[Renojackson's Awesome lib](https://github.com/RenoJson/ARM64_example_injection_for_PvZ2/)** - Bunches of cool stuff for ARM64 lib
- [**Snowie's lib**](https://docs.google.com/document/d/19QHfOEH8m9cn9DTCF7gGqe-M2IGAHYiUU4wgd0guKf8/edit?tab=t.0#heading=h.7ifa0oiaoxmt) - Because Slib's libPvZ2 changed, you'll need this

---

# License

CC0 1.0. Do whatever, don't blame me.
Crediting isn't required, but it's appreciated. :c

PvZ2 belongs to PopCap / EA. Not affiliated, not endorsed, not sued (yet).

---

# note
SANDBOX IS FINALLY FINISHED BOIIIIIIIIII, source code expected in march 2027