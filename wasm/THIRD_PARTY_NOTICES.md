# Third-party notices

The generated `dist/` artifacts include the libchewing 0.8.5 C backend and its
dictionary data. libchewing is distributed under the GNU Lesser General Public
License, version 2.1 or later. Its source and license are available at:

<https://github.com/chewing/libchewing/tree/v0.8.5>

The Emscripten compatibility patch used to rebuild that dependency is included
in `patches/libchewing-0.8.5-emscripten.patch` in the repository source tree.

## Ari and context model

Ari's portions of the 2.9.0 build are distributed under GPL-3.0-only.
The [Ari IME 2.9.0 source](https://github.com/kaiyasi/Ari-IME/tree/v2.9.0)
includes the build scripts and the libchewing compatibility patch.
Earlier Ari WebAssembly releases retain their original license terms.

The runtime package includes separate CC BY-SA 4.0 character model data.
See the included [model attribution](licenses/context-model.md).
