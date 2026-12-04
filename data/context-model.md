# Ari character context model

The separate data file `context-model.bin` is licensed under [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/). It is an adaptation of `chars.bin` from [Project Key v0.13.0](https://github.com/KoukeNeko/Project-Key/releases/tag/v0.13.0) by KoukeNeko and Project Key contributors. See the [original model notice](https://github.com/KoukeNeko/Project-Key/blob/v0.13.0/tools/bigram-trainer/MODELS-NOTICE.txt) for source and training details.

Ari retains the most frequent Han character pairs and triples in the model, drops boundary and non-BMP entries, folds in the original backoff weights for retained entries, and quantizes negative log probabilities. It includes no source sentences. The [generator](https://github.com/kaiyasi/Ari-IME/blob/main/scripts/compact_context_model.py) takes the original `chars.bin` and an output filename. The original release file has SHA-256 `dbdff0b7159d72833f86e455edcb48655129f58a9b29e8108cf90b43d8a375ac`. The generated Ari file has SHA-256 `01b3f875e89910a3bb84a80cdf6baaa684c117faa1aacab873fd768ad950c8b7`.

Project Key credits these corpus sources:

- Taiwan Traditional Chinese web text from `agentlans/fineweb2-chinese`, derived from HuggingFaceFW/fineweb-2, under ODC-BY.
- Taiwan Traditional Chinese Q&A from `twinkle-ai/tw-reasoning-instruct-50k`, under MIT.
- Legislative Yuan Gazette (立法院公報), provided by the Legislative Yuan through the g0v Legislative Yuan API, under the Open Government Data License, version 1.0. Some passages were rewritten using MediaTek Research's Breeze-7B-Instruct-v1_0, under Apache 2.0.
- Traditional Chinese Wikinews contributors via `erhwenkuo/wikinews-zhtw`, under CC BY-SA 3.0.
- Mozilla Common Voice 25 zh-TW validated transcripts via `OpenFormosa/common_voice_25_zh-TW`, under CC0 1.0.
- Chinese Wikipedia contributors via `wikimedia/wikipedia` (20231101.zh), under CC BY-SA 4.0, converted to Taiwan Traditional Chinese with OpenCC.
