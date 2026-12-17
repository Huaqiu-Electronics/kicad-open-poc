# Test data

Minimal KiCad 10 projects used to exercise `kicad-open-poc.exe` without touching real designs.
KiCad may create `~*.lck` lock files and `.hq/` caches while a project is open; these are
ignored by git.

Fixtures:

| Fixture | Location | Design files | Purpose |
|---|---|---|---|
| `Test` | `test-data/Test/Test.kicad_pro` | `.kicad_sch` + `.kicad_pcb` | Basic dual-editor project; fresh launch, cross-editor, and repeat-run tests |
| `My Design` | `test-data/My Design/My Design.kicad_pro` | `.kicad_sch` + `.kicad_pcb` | Path containing a space; both editors |
| `测试板` | `test-data/中文项目/测试板/测试板.kicad_pro` | `.kicad_sch` + `.kicad_pcb` | Path containing Chinese characters; both editors |
| `PCB Only` | `test-data/PCB Only/PCB Only.kicad_pro` | `.kicad_pcb` only | PCB operation without requiring `.kicad_sch`; missing-schematic negative test |
| `Schematic Only` | `test-data/Schematic Only/Schematic Only.kicad_pro` | `.kicad_sch` only | Schematic operation without requiring `.kicad_pcb`; missing-PCB negative test |

To copy the main path-compatibility fixtures to `C:\Projects`:

```powershell
$src = 'C:\code\kicad-open-poc\test-data'
New-Item -ItemType Directory -Force -Path 'C:\Projects\Test','C:\Projects\My Design','C:\Projects\中文项目\测试板' | Out-Null
Copy-Item -LiteralPath "$src\Test\Test.kicad_pro","$src\Test\Test.kicad_sch","$src\Test\Test.kicad_pcb" -Destination 'C:\Projects\Test'
Copy-Item -LiteralPath "$src\My Design\My Design.kicad_pro","$src\My Design\My Design.kicad_sch","$src\My Design\My Design.kicad_pcb" -Destination 'C:\Projects\My Design'
Copy-Item -LiteralPath "$src\中文项目\测试板\测试板.kicad_pro","$src\中文项目\测试板\测试板.kicad_sch","$src\中文项目\测试板\测试板.kicad_pcb" -Destination 'C:\Projects\中文项目\测试板'
```

Then run, for example:

```powershell
.\build-release\kicad-open-poc.exe --editor schematic --timeout-ms 20000 "C:\Projects\中文项目\测试板\测试板.kicad_pro"
.\build-release\kicad-open-poc.exe --editor pcb --timeout-ms 20000 "C:\Projects\中文项目\测试板\测试板.kicad_pro"
```

Close the test KiCad windows before cleaning up generated `~*.lck` / `.hq` files.