# Ari IME 2.8.1

This patch release restores easy access to pure-English mode and prevents
duplicate display of committed text in some applications.

## Input behavior

- Right Shift toggles forced pure-English mode by default. The shortcut can be
  changed in Ari IME settings; Ctrl+Space remains a compatibility shortcut
  when Fcitx5's global trigger has been reassigned.
- Clear the client's live pre-edit before sending a commit, preventing stale
  pre-edit text from appearing beside the committed text after Enter.
- Add regression coverage for the mode toggle action and ensure a second Enter
  with no pre-edit does not commit the previous text again.

## Packages

The native Fcitx5 project and Arch and Debian packages are version 2.8.1. The
WebAssembly input core is unchanged, so `@ari-ime/wasm` remains at 2.8.0.
