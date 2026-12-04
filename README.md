# Logos Blockchain Module

A Logos core module that wraps the [logos-blockchain](https://github.com/logos-blockchain/logos-blockchain) C bindings.

## Unofficial Windows build

This fork (default branch `windows-0.4.0`) is an unofficial Windows build of the Logos Blockchain node
for Logos Basecamp on Windows 10/11 x64. It is not an official Logos or Basecamp release and is not
endorsed by the Logos project. Maintainer: OPDE.

Users: download `blockchain_module-0.4.2-windows-x86_64.lgx` from the newest
[release](https://github.com/yayguru/logos-blockchain-module/releases)
(current: [v0.4.2-windows.1](https://github.com/yayguru/logos-blockchain-module/releases/tag/v0.4.2-windows.1))
and follow the **[user guide](https://github.com/yayguru/logos-blockchain-ui/blob/windows-0.4.1/WINDOWS.md)**
(install the module first, then UI [v0.4.1-windows.2](https://github.com/yayguru/logos-blockchain-ui/releases/tag/v0.4.1-windows.2),
or use the installer zip on that UI release). Build details and changes against upstream: [WINDOWS.md](WINDOWS.md).

### Build and inspect

```bash
nix build '.#lgx'
```
