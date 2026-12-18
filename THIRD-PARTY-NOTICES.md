# Third-party notices

HanamiVoice is Hanami's noise suppression module: HanamiVoice.exe, the engine that takes the noise out
of the microphone, and the helper that installs VB-CABLE. Its own code is under the MIT licence
(LICENSE). It is built with this, unchanged, as source:

| Component | Licence | Source |
|-----------|---------|--------|
| faster-enhancer.c | MIT, Copyright (c) 2026 faster-enhancer.c contributors | `faster-enhancer-LICENSE.txt`, `faster-enhancer-NOTICE.txt` |
| FastEnhancer (the FastEnhancer-Medium model; `fe.q8` holds its pretrained weights, fine-tuned and quantized) | MIT, Copyright (c) 2025 AHN Sung Hwan | https://github.com/aask1357/fastenhancer |

Their licence texts and notices are carried beside the engine, as `faster-enhancer-LICENSE.txt` and
`faster-enhancer-NOTICE.txt`.

The fine-tuning used VoiceBank-DEMAND (CC BY 4.0), the SKAID dataset (CC BY 4.0), Sony's Keyboard Sound
Dataset (MIT) and CC0 and CC BY 3.0 clips from FSD50K. Their credits, with every CC BY clip by name, are in
`fe-training-data.txt`. No audio from them is included.

## VB-CABLE (`vbcable\`)

VB-CABLE, the virtual audio cable noise suppression plays into, is a VB-Audio Software
application by Vincent Burel. Its origin is www.vb-cable.com. **VB-CABLE is donationware: all
participations are welcome** (https://vb-audio.com/Cable/).

HanamiVoice carries the VB-CABLE driver pack (VBCABLE_Driver_Pack46.zip) as is, without any
modification, as VB-Audio's licensing terms allow (https://vb-audio.com/Services/licensing.htm),
and installs it only when asked to, from Hanami's Settings > Noise suppression, with VB-Audio's own
setup (`VBCABLE_Setup_x64.exe`). After installing it, HanamiVoice names VB-CABLE's two endpoints
Hanami Microphone (CABLE Output) and Hanami Microphone Feed (CABLE Input), as Windows' Sound
settings would; the driver itself is not changed. VB-CABLE's own licence is in `vbcable\readme.txt`.
VB-CABLE is Copyright (c) V. Burel 2010-2024, all rights reserved, and is not covered by
HanamiVoice's licence.
