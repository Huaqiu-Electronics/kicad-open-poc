# Test data

Minimal KiCad 10 projects used to exercise `kicad-open-poc.exe` without touching real designs.
Each project contains only `<stem>.kicad_pro` and `<stem>.kicad_sch`; KiCad may create
`~*.lck` lock files and `.hq/` caches while a project is open, which are ignored by git.

Fixtures:

| Fixture | Location | Purpose |
|---|---|---|
| `Test` | `test-data/Test/Test.kicad_pro` | Basic project; fresh launch and repeat-run tests |
| `My Design` | `test-data/My Design/My Design.kicad_pro` | Path containing a space |
| `测试板` | `test-data/中文项目/测试板/测试板.kicad_pro` | Path containing Chinese characters and a space-free nested directory |

To reproduce Experiment D exactly at the paths named in the task, copy the fixtures:

```powershell
$src = 'C:\code\dsh-pcb-eda\poc\kicad-open-poc\test-data'
New-Item -ItemType Directory -Force -Path 'C:\Projects\Test','C:\Projects\My Design','C:\Projects\中文项目\测试板' | Out-Null
Copy-Item -LiteralPath "$src\Test\Test.kicad_pro","$src\Test\Test.kicad_sch" -Destination 'C:\Projects\Test'
Copy-Item -LiteralPath "$src\My Design\My Design.kicad_pro","$src\My Design\My Design.kicad_sch" -Destination 'C:\Projects\My Design'
Copy-Item -LiteralPath "$src\中文项目\测试板\测试板.kicad_pro","$src\中文项目\测试板\测试板.kicad_sch" -Destination 'C:\Projects\中文项目\测试板'
```

Then run:

```powershell
.\build\kicad-open-poc.exe --timeout-ms 20000 "C:\Projects\中文项目\测试板\测试板.kicad_pro"
```

Close the test KiCad windows before cleaning up generated `~*.lck` / `.hq` files.