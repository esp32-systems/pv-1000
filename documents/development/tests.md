# Tests

| Test | Against | Takes |
| --- | --- | --- |
| `python3 source/demo/enhtest.py` | What each enhancement should do, by its own cartridge (`make` in `source/demo` builds it, with `zasm`) | 10 seconds |
| `make accesstest` in `source/pv1000`, then `python3 source/scripts/cartridge_test.py` | The memory and ports each cartridge may use. It writes `mirror.md`. It needs the cartridges, in `disks/` | 5 minutes a cartridge, or `-s <seconds>` |
| An unattended run, below | The picture, looked at | A second |

```
build/pv1000 -headless -storage disks -cart demo/tilemask.bin -speed 0 -frames 400 -screenshot 1.ppm
```

To see that a change has altered nothing, run each cartridge with `-speed 0 -frames 1500 -start 300`, `-screenshot` and `-wav`, before and after, and compare the files.
