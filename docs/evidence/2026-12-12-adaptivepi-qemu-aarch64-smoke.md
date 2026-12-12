# Evidence: 0.2.2 AdaptivePi package on QEMU AArch64 (manual smoke test)

| Item | Value |
| --- | --- |
| Date | 2026-12-12 |
| Run by | Romanr92 (owner); facts collected and verified for #136 |
| Kind | Manual consumer smoke test, not the unit suite on a target |
| Result | **Passed**: correct output, exit code 0 |

## What was tested

| Item | Value |
| --- | --- |
| Release | [`0.2.2`](https://github.com/Romanr92/Adaptive_JSON5/releases/tag/0.2.2), tag at `5b6a0d345ae5fa78d13d7869b8a9bc64aa99af81` |
| Package | `AdaptiveJSON5-0.2.2-adaptivepi-aarch64-yocto5.0.20-sdk0.2.0-gcc.tar.gz` |
| Package SHA-256 | `a0e0196dae223ad658f084ae31ab40c4cf1ab2ddce353e1fe534535cf4a67ab6`: identical in the consumer's pin, the published archive and the release's `.sha256` |
| Provenance attestation | `gh attestation verify <archive> --repo Romanr92/Adaptive_JSON5`: passed |
| SBOM attestation | Same, with `--predicate-type https://spdx.dev/Document/v2.3`: passed |

## Consumer

| Item | Value |
| --- | --- |
| Project | AdaptivePi, commit `890857c7bd45d729b05f585fc0c527b769ffcd84` |
| Uncommitted at the time of the run | `apps/json-example/`, `cmake/AdaptiveJSON5Release.cmake`, `cmake/ImportAdaptiveJSON5.cmake` (new); `CMakeLists.txt`, `CMakePresets.json`, `README.md` (modified). The run cannot be reproduced from the commit alone until these are committed. |
| Import | `adaptive_json5_import_release(VERSION 0.2.2 PROFILE adaptivepi-aarch64-yocto5.0.20-sdk0.2.0-gcc SHA256 a0e0196d…7ab6)` with `ImportAdaptiveJSON5.cmake` from the package |
| Build | CMake preset `debug-qemu-app` (Ninja) with the AdaptivePi SDK sysroots (Yocto 5.0.20, `cortexa57-poky-linux`) |
| Application | `apps/json-example`, binary SHA-256 `da80ccb0e7b799677eb2223c21a1d6ac57867823b5b15c92d0b9dbd8c774670e` (identical in the build tree and on the guest) |

## Environment

| Item | Value |
| --- | --- |
| Emulator | QEMU 11.1.2, `qemu-system-aarch64 -machine virt -cpu cortex-a57 -smp 4 -m 256` |
| Guest OS | Poky (Yocto Project Reference Distro) 5.0.20 (scarthgap), image `adaptive-pi-image-qemuarm64.rootfs-20260920132257.ext4` |
| Guest kernel | Linux 6.6.151-rt31-yocto-preempt-rt, SMP PREEMPT_RT, aarch64 |
| Host | Arch Linux on WSL2 (kernel 6.18.33.2-microsoft-standard-WSL2), Windows 11 |

## Commands

```sh
cmake --preset debug-qemu-app
cmake --build --preset debug-qemu-app
scripts/qemu/deploy-binary.sh build/debug-qemu-app/apps/json-example/json-example
scp -P 2222 apps/json-example/example.json root@localhost:/tmp/adaptive-pi-example.json
ssh -p 2222 root@localhost /usr/local/bin/json-example /tmp/adaptive-pi-example.json; echo "exit=$?"
```

Input (`/tmp/adaptive-pi-example.json` on the guest):

```json
{
  "name": "AdaptivePi QEMU",
  "port": 30509,
  "enabled": true
}
```

Output:

```text
name: AdaptivePi QEMU
port: 30509
enabled: true
exit=0
```

Pass criterion: all three values printed equal the input, and the exit code is 0.

## What this shows, and what it does not

- **Shows:** the published 0.2.2 AdaptivePi package can be imported through its pinned
  checksum, linked into a consumer application and used to parse and read a JSON document
  correctly on emulated AArch64 (Cortex-A57, Linux PREEMPT_RT).
- **Does not show:** the unit suite running on a target (that plan is deferred to #115);
  behavior on real hardware; timing, stack usage or memory use on the target; any other
  input than the one above. It is a single manual run, not a CI result.
