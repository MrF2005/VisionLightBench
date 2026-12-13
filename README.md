# VisionLightBench

Measures how lighting level affects computer vision detection.

A Raspberry Pi with a VEML7700 sensor logs lux, a capture tool tags camera
frames with each reading, and a benchmark reports detection performance
against light level.

| Part | Status |
|---|---|
| [VEML7700 driver (C)](logger/veml7700) | Written, tested against a fake sensor |
| Lux service | Planned |
| Capture tool | Planned |
| Benchmark and report | Planned |
