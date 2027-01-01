# Signed release manifests: design only, no production trust anchor

Status: **design only**, nothing of it is built. Studio does not verify signatures, ship a production public key, or treat an unsigned ZIP as signed. The install path in `js/releases.js` and `js/release-verify.js` is unchanged: HTTPS to the release page, GitHub's published SHA-256 and size, the exact allowed file list, and CRC-32. That proves which bytes were downloaded; it does not prove who built them.

## Problem

`autoexec.bin` is deterministic AES-CBC ciphertext with no signature or MAC. A whole-image swap is therefore outside the protection of hashes inside the image, and Studio's current checks cannot tell a maintainer's build from a replacement served with matching metadata. A signed manifest is one part of the answer; it must be designed together with a reviewed key ceremony and recovery story, not silently switched on.

## Proposed manifest

A future `extendrr-release-manifest/v1` is a UTF-8 JSON object with, at least:

- `product`, `version` and `tag`, all checked against the release name and settings file;
- `zip`: exact asset name, byte length and SHA-256;
- `source`: the source commit and the SHA-256 of the clean-room `source.tar.gz` that built it;
- `autoexec`: the names and SHA-256 values of the three files inside `autoexec.bin`, as `verify_autoexec.py` reads them back, so a signer attests to the packed loader, injector and library, not only the outer ZIP;
- `legal`: the required licence/notice names, including `LGPL-2.1.txt` and `GCC-RUNTIME-EXCEPTION-3.1.txt`;
- a signature envelope outside the signed payload: `algorithm`, `keyId`, public key or a reviewed reference to it, and the signature.

The signed bytes are the RFC 8785 canonical JSON of the manifest, not a pretty-printed rendering. The signature is Ed25519 over those bytes. The envelope's `keyId` selects a key; it never supplies trust by itself.

## Trust bootstrap (not implemented)

A production version needs a separate, reviewed decision:

1. Generate release keys offline, with the private key held by a maintainer or signing service, never in this repository or a browser.
2. Publish the public-key fingerprint through a channel independent of GitHub release assets, and have a person compare it before enabling it in Studio. No key in the repository is trusted merely because it is there.
3. Pin the accepted key ID and fingerprint in reviewed source, with an explicit rotation/revocation list and a documented emergency path. An unknown key is a refusal, not a prompt to trust whatever the manifest names.
4. Fail closed on a missing, malformed, expired or wrong-key signature once the feature is enabled. Do not silently fall back to unsigned for a release that previously had a valid signature.
5. Keep the current SHA-256/size checks as defence in depth, and state in the UI that a signature proves a key holder signed the manifest, not that the build is safe or hardware-tested.

Until those steps are done, a `signed` label or a `publicKey` field in a release asset must not change what Install does.
