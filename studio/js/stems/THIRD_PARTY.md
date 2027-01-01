# Stems tool: third-party notices

The Stems page is GPL-3.0-or-later, as is ExtendRR Studio. The following third-party code is bundled into `js/stems/dist/` by `tools/build-stems.mjs`; the model weights are not bundled.

| Component | Licence | Source / grant |
|---|---|---|
| `@audio/neural-separate` | MIT | https://github.com/audiojs/neural |
| `@audio/neural-runtime` | MIT | https://github.com/audiojs/neural |
| ONNX Runtime Web | MIT | https://github.com/microsoft/onnxruntime |
| libflac.js | MIT | https://github.com/mmig/libflac.js, © 2014-2020 DFKI GmbH |
| libFLAC, compiled into libflac.js | BSD-3-Clause | https://xiph.org/flac/, © 2000-2009 Josh Coalson, 2011-2014 Xiph.Org Foundation |
| rekordbox-parser | LGPL-3.0-or-later | https://github.com/evanpurkhiser/rekordbox-parser |
| Kaitai Struct | Apache-2.0 | https://github.com/kaitai-io/kaitai_struct_javascript_runtime |
| pako (via browserify-zlib) | MIT / Zlib | https://github.com/nodeca/pako |
| Browser polyfills (`buffer`, `stream`, `util`, `assert`, `string_decoder`, `process`, `browserify-zlib`, `iconv-lite`) | MIT | https://www.npmjs.com/ |
| OverCue format | MIT | https://github.com/OverCue-gg/overcue-stems-format |

The build copies the packages' own licence files beside the bundle. For a package that comes without one it writes a notice from the package's own
description: name, version, licence, authors and address. `package-lock.json` records exact versions and transitive packages.

## Model weights (downloaded, never bundled)

The files come from the repositories of the library's makers on huggingface.co (`audiojs/scnet`, `audiojs/scnet-large`): copies converted to ONNX and made smaller.

- **SCNet / SCNet-large** — MIT. Author: starrytong. Source: https://github.com/starrytong/SCNet. The author explicitly confirmed the released SCNet and SCNet-large pretrained weights are MIT and may be redistributed, including ONNX conversion, with attribution: https://github.com/starrytong/SCNet/issues/35#issuecomment-4999873539
- **HTDemucs/Demucs weights are not offered.** The author said the weights are not covered by the code's MIT licence and are for scientific purposes: https://github.com/facebookresearch/demucs/issues/327

The models were trained on MUSDB18-HQ. The authors' weight grants are recorded above; the rights to the training songs are a separate question, which those grants do not answer.
