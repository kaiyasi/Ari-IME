# Ari IME 2.9.0

Ari now uses nearby Chinese words to rank homophones and recovers some
extra-key typos in Bopomofo phrases. The release also improves correction of
mixed Chinese and English text.

- Contextual ranking applies across dictionary entries and respects explicit
  candidate choices. For example, it can prefer 很常出現 in a frequency
  expression while preserving 很長一段時間 in a duration expression.
- Typo recovery can discard an extra adjacent key when the remaining input
  resolves to a supported phrase.
- Selecting and committing the exact raw-key candidate teaches Ari a complete
  identifier such as `code0315` for subsequent input.
- Reconversion preserves surrounding English, punctuation and emoji when
  correcting a Chinese segment.
- A lone Right Shift tap toggles pure English. Holding Right Shift while typing
  a capital letter keeps the current input mode.

Contextual ranking remains bounded. The desktop evaluation still produced
全力義務 for one 權利義務 key trace. New identifiers may require a raw-key
selection before Ari learns them.

The [context model](https://github.com/kaiyasi/Ari-IME/blob/v2.9.0/data/context-model.md) is derived from
Project Key v0.13.0 data under CC BY-SA 4.0. Ari's own code is GPL-3.0-only.
