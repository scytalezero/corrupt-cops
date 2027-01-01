# ViceHook 0.37.0 SDK verification

Date: 2027-01-01

The kit at `vilaherba-design/gta6-mod-team` commit `2ea35dde45f88aab0d1d767cfc3107d326e5c5af` bundles `sdk/vicehook-0.37.0`. This note records the comparison against the official ViceHook **v0.37.0** release. No SDK or binary was downloaded from any other source.

## Official sources used

| What | URL | Identity |
|---|---|---|
| Release page | https://github.com/0x000NULL/vicehook/releases/tag/v0.37.0 | tag `v0.37.0` |
| Release zip | https://github.com/0x000NULL/vicehook/releases/download/v0.37.0/ViceHook-0.37.0-windows-x64.zip | GitHub asset digest `sha256:462dfc678114650eea09d7da14a243538deab382b1a9a5778999b6f740312fe6` |
| Zip checksum file | https://github.com/0x000NULL/vicehook/releases/download/v0.37.0/ViceHook-0.37.0-windows-x64.zip.sha256 | same hash |
| Tagged source | https://github.com/0x000NULL/vicehook/tree/v0.37.0 | commit `cc6d716949e9d01c3fb5f896552adfd5a3e00d97` |

The downloaded zip hashed to `462dfc678114650eea09d7da14a243538deab382b1a9a5778999b6f740312fe6`, matching both the `.sha256` asset and GitHub's asset digest.

The tagged source tree does **not** contain `sdk/lib/ViceHook.lib`. The prebuilt library ships in the release zip (`SDK/lib/ViceHook.lib`) and in the tagged C++ template (`template/SDK/lib/ViceHook.lib`).

## Result

**Verified.**

- `lib/ViceHook.lib` is byte-identical to the official v0.37.0 release zip and to the tagged template copy.
- The four SDK headers (`inc/main.h`, `inc/nativecaller.h`, `inc/natives.h`, `inc/types.h`) are byte-identical to the tagged v0.37.0 source.
- The same headers in the release zip differ from the kit **only by CRLF vs LF line endings**. After converting CRLF to LF, every header is identical. That is Windows packaging of the zip, not a content change.

The stop condition (lib or headers do not match the official release, or the release cannot be found) did not trigger: the official release was found, the library matches the release asset, and the headers match the tagged release source.

## `ViceHook.lib`

| Copy | SHA-256 | Size |
|---|---|---|
| Kit / this repo `sdk/vicehook-0.37.0/lib/ViceHook.lib` | `fc4e8a578f01cebd32e0eb87041db7b100ac955189101be5b5d657cd1db99866` | 69668 |
| Release zip `SDK/lib/ViceHook.lib` | `fc4e8a578f01cebd32e0eb87041db7b100ac955189101be5b5d657cd1db99866` | 69668 |
| Release zip `templates/cpp/SDK/lib/ViceHook.lib` | `fc4e8a578f01cebd32e0eb87041db7b100ac955189101be5b5d657cd1db99866` | 69668 |
| Tagged source `template/SDK/lib/ViceHook.lib` | `fc4e8a578f01cebd32e0eb87041db7b100ac955189101be5b5d657cd1db99866` | 69668 |

## Headers: kit vs tagged source `sdk/inc/` (LF)

| File | Kit SHA-256 | Tagged source SHA-256 | Result |
|---|---|---|---|
| `inc/main.h` | `db2359012fd0097813e7a5ee8cb07dd26c635a2cd8139e412d4f88e30414650e` | same | MATCH |
| `inc/nativecaller.h` | `e58040f98946d93a1909ef73e5805b2b33178f2a2e721e7b3b38e311a0c7bfb0` | same | MATCH |
| `inc/natives.h` | `57a3dbc07e4e2e77e1a94e1b511f3f8a64700c4b73c2dd2473168308293ec384` | same | MATCH |
| `inc/types.h` | `8dbdc6246b6fcf915d14b4ee8a594446334e0af10db2c6ab745bb3bd8abc97fe` | same | MATCH |

## Headers: kit vs release zip `SDK/inc/` (CRLF)

Raw SHA-256 differs because the zip uses CRLF. Content after LF normalization matches.

| File | Kit SHA-256 (LF) | Release zip SHA-256 (CRLF) | LF-normalized content |
|---|---|---|---|
| `inc/main.h` | `db2359012fd0097813e7a5ee8cb07dd26c635a2cd8139e412d4f88e30414650e` | `31c3e8e671ff5e2c6f3ca05dcdded935f395194c782bd3ea9bb41839e7e81db6` | identical |
| `inc/nativecaller.h` | `e58040f98946d93a1909ef73e5805b2b33178f2a2e721e7b3b38e311a0c7bfb0` | `431a5ca7898dca8ecf1f62fec8958b78eb2e9825e93a648e83f7ad59682ba127` | identical |
| `inc/natives.h` | `57a3dbc07e4e2e77e1a94e1b511f3f8a64700c4b73c2dd2473168308293ec384` | `990cd983d63afdfc40e7fa9ea6184aba325e8ba4243b66b0eb13a7acbe920dc5` | identical |
| `inc/types.h` | `8dbdc6246b6fcf915d14b4ee8a594446334e0af10db2c6ab745bb3bd8abc97fe` | `4844da41634fcd145481ebfe0f2f6f897fc079dc40ba60f018e6619685cf01cb` | identical |

## Other files the kit SDK ships

Compared with tagged source `sdk/` at `cc6d716949e9d01c3fb5f896552adfd5a3e00d97`:

| File | Kit SHA-256 | vs tagged source |
|---|---|---|
| `abi/exports.txt` | `612d3e7857e464946ae176f6d4eb753370b6e22405a528cf3bb5a17495479deb` | MATCH |
| `abi/natives.txt` | `997d639f2b5c23f3a5e9d1a99ce9f394d951960590ab074f10c308af50041472` | MATCH |
| `compat/shvi/LICENSE` | `7d03172fe49e3f60466badac47b3ddf015c3b3c5bca7afbdf55921f21c030c3d` | MATCH |
| `compat/shvi/shvi.h` | `f7fe35b3ce5bd9541eb46600e960d813fb3f43dc1f12b424f361d26afff9704a` | MATCH |
| `compat/shvi/version.h` | `70cbc8abfd3642df59b6d4920ab674c7795747fd3276e7d20d182b1d10050712` | MATCH |
| `compat/victory/LICENSE` | `b07694e899bad2e643d4f25780041751942e18f157d55fa60b1376dc2a1af971` | MATCH |
| `compat/victory/victory_mod_sdk.h` | `a0395b95be1ee2a04cdaeb5a7903668f4a8632498956d0f0f5cb48a904cc39dc` | MATCH |
| `compat/vise/LICENSE` | `7d03172fe49e3f60466badac47b3ddf015c3b3c5bca7afbdf55921f21c030c3d` | MATCH |
| `compat/vise/vise.h` | `2e55ba883d8ea95cc8ccb2de00bceea0db4dbb37f5f3de62c0422af3af6d4cb7` | MATCH |
| `sim/CMakeLists.txt` | `3d6850d26af0a1d514acb6fe5b38b98db3b147963fddb9385a9209da3b7142cd` | MATCH |
| `sim/README.md` | `d8ccecfc6f959b80b0aeade0618ec1a344061a44df4e0ab242766edd9566f790` | MATCH |
| `sim/names.inc` | `00ff828ddb899872c73e9f28556cf3e74b15f7a5fd705d0bba1cc521fa120bb6` | MATCH |
| `sim/run.cpp` | `630d61bd777a5c335758db09fdcfba102c9a64f02a9faba433bea7be134eff8a` | MATCH |
| `sim/stubs.inc` | `3a32e70347081435eb7b61f1ada8686c7b43ad26e73ff95ab1785db9be56ee0a` | MATCH |
| `sim/vhsim.cpp` | `dc2f28d8de65846d85c14f65114272312801e09dddd5ea07688f2a1e784f113f` | MATCH |
| `LICENSE` | `60427ca4ff6796cbc6cb620ceeca02187f6f4e9db3e92bda7119c59fe9a84201` | MATCH vs tagged repo root `LICENSE` |
| `NOTICE.md` | `6869a0c0561ab79a0b8ff2bb4dc443e5a75907e996d4095c5917b82fc2087ba6` | MATCH vs tagged repo root `NOTICE.md` |
| `LICENSE-nativedb` | `d07988f4be47912f75a73b44da8a9c0b602bf6c8ced69de858b848f379ecd973` | MATCH vs release zip `templates/cpp/SDK/LICENSE-nativedb` |

The tagged source `sdk/` also contains `conformance/` and `rust/`, which the kit does not vendor. The release zip also ships `SDK/js/vh.d.ts`, which the kit does not vendor. Those extras are outside the bundled C++ SDK the mod builds against.

Release-zip `sim/*` files likewise differ from the kit only by CRLF vs LF; LF-normalized content matches the tagged source.

## NativeDB table

`nativedb/natives-1794606036.json` SHA-256 `cac901d21607a6caac392ad095224a6c0cbcd37782d7386db4bf70d0f0806e59` matches tagged ViceHook `data/natives-1794606036.json`.

## Kerosene addon header

The kit also vendors `sdk/kerosene-addon-1.4/kerosene_addon.h` from the official Kerosene repository.

| What | URL | Identity |
|---|---|---|
| Tagged source | https://github.com/ACDevkit/Kerosene/tree/v0.15.0-alpha | commit `b811081d50ae3c2062f5ef79d50c26043cdca6e1` |
| Header in that tag | `include/kerosene_addon.h` | |

| Copy | SHA-256 | Size |
|---|---|---|
| Kit / this repo `sdk/kerosene-addon-1.4/kerosene_addon.h` | `39ce82a3206e59a98c6f9ff27352c1159aeafb61cc6d2a038bc5d7e05cef03ef` | 129692 |
| Official tag `include/kerosene_addon.h` | `39ce82a3206e59a98c6f9ff27352c1159aeafb61cc6d2a038bc5d7e05cef03ef` | 129692 |

What was checked: cloned https://github.com/ACDevkit/Kerosene at tag `v0.15.0-alpha`, confirmed `git rev-parse HEAD` = `b811081d50ae3c2062f5ef79d50c26043cdca6e1`, then compared `include/kerosene_addon.h` with this repo's `sdk/kerosene-addon-1.4/kerosene_addon.h` using SHA-256 and `cmp`. Both files are 129692 bytes.

Result: **MATCH**, byte-for-byte. No Kerosene binary was downloaded.
