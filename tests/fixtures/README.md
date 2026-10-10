# Reference fixtures

Copied without modifying bytes from the owner's Desktop on 10 October 2026.
The script is a historical reference, not an application/runtime dependency.
The fixtures retain the original exporter comments, including its source path.

| File | SHA-256 |
| --- | --- |
| original.gcode | 590FDBB37DFC003E6B0574EAEE79DD94590D4072947E279AADBB93AF63E71971 |
| reference.corrected.gcode | 2A874AA62F87051BF651D07D1E6A5DB19C2E7FE78A707F15367CA074D3AF0C6A |
| reference-script.mjs | 1BB6BE7478B6D5AF6B3DC14A2191CCFEBF609765265268947A07C489618D002B |

Reference settings: source pen-up 2, drawing Z -11.5, lower limit -15;
X range 0..120 with offsets 0..-2; Y range 0..250 with offsets 0..-0.5.
Continuous endpoint mode corrects 76 explicit drawing Z commands and inserts
842 Z words. Drawing Z spans -13.6116 through -11.7125 mm.

The C++ test compares every interpreted XY/Z endpoint against the reference,
checks source-byte retention, and separately exercises malformed input,
comments, modal state, clamping, repeat calculations, and export protection.
