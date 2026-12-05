# Pure Liquid Crimson Desert External Reverse engineering

# IDA Analysis

## Import table reconstruction in IDA
When you analyse the `CrimsonDesert.exe` in IDA you will get a message that IAT
couldnt be constructed.  
To Fix this open up the exe in IDA but don't analyse it yet but rebase it to 0x0.  
Startup `Crimson Desert` and launch the Project `MissingSegmentDumper`.  
Follow the instructions and import the generated `.reloc.bin` according to the log.  
Run `import_reconstructor_walk.py` in IDA to reconstruct a few found imports from the `impdata` section.  
After that run the `ImportsDumper` project from this solution and update the list  
in `import_fixer2.py` from the result of the `ImportsDumper`.  
This will assign all the imports in the previously imported `.reloc` section as you can see in the screenshot.  

![IDAIMPORTS_FIX](IDAIMPORTS_FIX.png)

## VTable RTTI Reconstruction in IDA  

To reconstruct VTable pointers from RTTI run `RTTIDumper`.  
This will generate a file called `crimson_desert_rtti_dump.txt`.  (*This script run for like 40 minutes on my i9 11900kf, so please be patient!!*)  
After that execute `rtti_dump_VTable_Rename` and select the file previously created.  
After that VTable pointers will be renamed which makes it easier to analyse stuff.  

![IDA_VTABLE_IMPORT](IDA_VTABLE_IMPORT.png)
![IDA_VTABLE_IMPORT_2](IDA_VTABLE_IMPORT_2.png)


Happy analysing :)








## Features
1. No Fall Damage
2. Unlimited Coins ( Need to trade once or give a beggar coins to update coins)
```c++
 // Activate this block: CrimsonDesert::UIGamePlayControlCommonCurrencyIndicator::GetInstance()->m_iCoins = 999000; // Give 1 coin to a beggar or trade to update coins
```
3. Coordinates in UI.
4. Unlimited height jump ( Press mousewheel ( Mouse 4) )


![preview](preview.png)



## Dependencies

- [LiquidHookEx](https://github.com/xsip/LiquidHookEx) — external hooking library, pulled in as a git submodule.
- [ImGui](https://github.com/ocornut/imgui) — Rendering library, pulled in as a git submodule.
- Windows, MSVC (v145 toolset), C++20.

## Building

```bash
git clone --recurse-submodules git@github.com:xsip/PureLiquid-Crimson-Desert-External.git
```

Open `CrimsonDesert-Developer-Console-Enabler.slnx` in Visual Studio, pick `Release|x64` - Debug wont work - and build.

If you already cloned without `--recurse-submodules`:

```bash
git submodule update --init --recursive
```

## Usage  
Join game and afterwards launch exe. Hooks will be applied. Press ```DEL``` to unload.

## Manager discovery and generation

`ManagerLoopDumper` (declared in `CrimsonDesert/Structures/ManagerLoopDumper.h`) discovers manager singletons in the running game. Manager loop functions share a common code pattern, so the dumper scans for that pattern, follows its RIP-relative reference to the global instance, and uses the instance's MSVC RTTI to identify its class. This lets it find manager types and their singleton offsets without maintaining a separate signature for each manager.

The API provides three operations:

- `Dump()` prints each discovered manager class, its loop function address, and the singleton offset to the console.
- `Generate(false)` creates a header for each unique manager, along with `Offsets.h` and `Include.h`. The generated `GetInstance()` methods use `GetOffsetFor()` to resolve offsets at runtime.
- `Generate(true)` creates the same headers but embeds the discovered offsets as constants and includes the generated offsets header.
- `GetOffsetFor("ManagerClassName")` lazily collects manager offsets on its first call and returns the requested offset, or `0` when the class was not found.

To generate manager headers, call `Generate()` after the process and module handles have been initialized (as they are in `External/Main.cpp`):

```cpp
CrimsonDesert::ManagerLoopDumper::Generate(); // defaults to runtime offset lookup
// CrimsonDesert::ManagerLoopDumper::Generate(true); // embed offsets in generated headers
```

The files are written to `GENERATED_MANAGERS_DIR`. Ensure that directory exists and is writable before generating. The scan depends on the manager-loop byte pattern and the executable's MSVC RTTI layout, so findings depend on a compatible game build and available RTTI.

## World map helper [Preview On YouTube](https://www.youtube.com/watch?v=XkqR7Fd9TyI)

`UIGamePlayControlRootWorldMap`, available through `GlobalContext::GetUIGamePlayControlRootWorldMap()`, exposes the currently hovered world-map marker. It reports whether a map item is hovered and provides the hovered icon container. The icon can supply its name and world position, which makes it useful for identifying points of interest and acting on their coordinates.

`RenderObjects::MapHelper` demonstrates this in the overlay. While the cursor is over a marker, it displays the marker name and coordinates beside the cursor. A left-button double-click writes that marker position to `CPosition::GetInstance()->vLocalPos`, teleporting the player to it. `GetWorldPosition()` applies the project's existing coordinate adjustment by default; pass `true` to get the unadjusted position.

To use the helper, add it to the renderer (the example registration is in `External/Main.cpp`):

```cpp
renderer.AddRenderObject(new RenderObjects::MapHelper());
```

This requires the overlay renderer to be enabled and the game world map to be open with a marker under the cursor. The helper reads the current hovered marker, so it does not enumerate or display every map marker at once.
