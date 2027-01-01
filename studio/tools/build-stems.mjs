/* Build the browser bundle for the Stems page. The model/runtime packages are
 * bundled so Studio can run from GitHub Pages or a local static server without
 * a CDN. The model weights are not in it: the page loads them on first use. */
import { build } from "esbuild";
import fs from "node:fs/promises";
import path from "node:path";
import { fileURLToPath } from "node:url";

const here = path.dirname(fileURLToPath(import.meta.url));
const root = path.resolve(here, "..");
const outdir = path.join(root, "js/stems/dist");
const vendor = path.join(root, "js/stems/vendor");
await fs.rm(outdir, { recursive: true, force: true });
await fs.mkdir(vendor, { recursive: true });
await fs.copyFile(path.join(root, "node_modules/libflacjs/dist/libflac.min.js"), path.join(vendor, "libflac.min.js"));
await fs.copyFile(path.join(root, "node_modules/libflacjs/dist/libflac.min.js.mem"), path.join(vendor, "libflac.min.js.mem"));
// These generic zlib diagnostics collide with the player-text check. Give the
// Studio import errors their own wording, keeping the original decoder intact.
const inflateMessages = {
  "invalid distance": "Back-reference exceeds the available history",
  "unknown header": "Unsupported flags in the compressed header",
  "invalid stored": "Stored block size mismatch",
  "too many length": "Excessive symbol count for lengths or distances",
  "invalid code lengths": "Malformed code-length table",
  "invalid bit length": "Malformed repetition of a bit length",
};
await build({
  plugins: [{
    name: "studio-inflate-diagnostics",
    setup(builder) {
      builder.onLoad({ filter: /pako[\/]lib[\/]zlib[\/]inf(?:late|fast)\.js$/ }, async ({ path: file }) => {
        const source = await fs.readFile(file, "utf8");
        const contents = source.replace(/strm\.msg = '([^']+)';/g, (line, message) => {
          const prefix = Object.keys(inflateMessages).find(key => message.startsWith(key + " "));
          return prefix ? `strm.msg = ${JSON.stringify(inflateMessages[prefix])};` : line;
        });
        return { contents, loader: "js" };
      });
    },
  }],
  entryPoints: [path.join(root, "js/stems/page.js"), path.join(root, "js/stems/api.js")],
  outdir,
  bundle: true,
  splitting: true,
  format: "esm",
  platform: "browser",
  target: ["es2022"],
  sourcemap: false,
  logLevel: "info",
  loader: { ".wasm": "file" },
  assetNames: "wasm/[name]-[hash]",
  publicPath: "./",
  external: ["node:*"],
  alias: {
    zlib: "browserify-zlib",
    buffer: "buffer",
    stream: "stream",
    util: "util",
    assert: "assert",
    string_decoder: "string_decoder",
    process: "process/browser",
  },
  define: { "process.env.NODE_ENV": '"production"' },
});
await fs.mkdir(path.join(outdir, "wasm"), { recursive: true });
// ONNX Runtime loads its .mjs and .wasm by name from the folder in wasmPaths (js/stems/page.js). Only the files that the bundle names can be
// asked for: the plain build (processor) and the asyncify build (WebGPU). The other variants in the package are for entry points not used here.
const runtime = new Set();
for (const name of await fs.readdir(outdir)) {
  if (name.endsWith(".js")) for (const [file] of (await fs.readFile(path.join(outdir, name), "utf8")).matchAll(/ort-wasm[\w.-]*\.(?:mjs|wasm)\b/g)) runtime.add(file);
}
if (!["mjs", "wasm"].every((end) => runtime.has(`ort-wasm-simd-threaded.${end}`))) throw new Error("The bundle does not name the files of ONNX Runtime: look at how onnxruntime-web loads them now");
for (const name of runtime) await fs.copyFile(path.join(root, "node_modules/onnxruntime-web/dist", name), path.join(outdir, "wasm", name));
const MIT = `Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
`;
const noticeDir = path.join(outdir, "licenses");
await fs.mkdir(noticeDir, { recursive: true });
for (const pkg of ["@audio/neural-separate", "@audio/neural-runtime", "onnxruntime-web", "libflacjs", "rekordbox-parser", "kaitai-struct", "iconv-lite", "browserify-zlib", "pako", "buffer", "stream", "util", "assert", "string_decoder", "process"]) {
  const dir = path.join(root, "node_modules", pkg), safe = pkg.replace(/^@/, "").replace(/\//g, "-");
  let found = 0;
  for (const name of await fs.readdir(dir)) {
    if (!/^(LICENSE|LICENCE|COPYING)/i.test(name)) continue;
    await fs.copyFile(path.join(dir, name), path.join(noticeDir, `${safe}-${name}`)); found++;
  }
  if (found) continue;                     // some packages have only a line in package.json: say what it says
  const about = JSON.parse(await fs.readFile(path.join(dir, "package.json"), "utf8"));
  if (about.license !== "MIT") throw new Error(`${pkg} has no licence file, and its licence is ${about.license}: add its notice by hand`);
  const by = (typeof about.author === "string" ? about.author : about.author?.name ?? "its authors").replace(/\s*<[^>]*>/, "");
  const at = (typeof about.repository === "string" ? about.repository : about.repository?.url ?? "").replace(/^git\+|\.git$/g, "");
  await fs.writeFile(path.join(noticeDir, `${safe}-NOTICE.txt`), `${pkg} ${about.version}\nBy ${by}\n${at}\n\nThe package has no licence file. Its package.json says: MIT.\n\n${MIT}`);
}
// libFLAC is compiled into libflac.js, whose package has only its own MIT text. BSD-3-Clause asks for the conditions with a binary
await fs.writeFile(path.join(noticeDir, "libFLAC-LICENSE.txt"), `libFLAC, compiled into libflac.js
https://xiph.org/flac/

Copyright (C) 2000-2009 Josh Coalson
Copyright (C) 2011-2014 Xiph.Org Foundation

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions
are met:

- Redistributions of source code must retain the above copyright
notice, this list of conditions and the following disclaimer.

- Redistributions in binary form must reproduce the above copyright
notice, this list of conditions and the following disclaimer in the
documentation and/or other materials provided with the distribution.

- Neither the name of the Xiph.org Foundation nor the names of its
contributors may be used to endorse or promote products derived from
this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
\`\`AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
A PARTICULAR PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL THE FOUNDATION OR
CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
`);
const ort = JSON.parse(await fs.readFile(path.join(root, "node_modules/onnxruntime-web/package.json"), "utf8")).version;
await fs.writeFile(path.join(noticeDir, "onnxruntime-web-third-party.txt"), `onnxruntime-web ${ort}: the libraries inside its .wasm files

ONNX Runtime is compiled together with libraries of others. Their names, authors and licence texts are in the project's own list for this version:
https://github.com/microsoft/onnxruntime/blob/v${ort}/ThirdPartyNotices.txt
`);
console.log("Stems bundle written to js/stems/dist");