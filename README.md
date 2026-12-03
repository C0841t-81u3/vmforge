# vmforge

A QEMU virtual machine manager with both a CLI (`vmforge`) and a Qt6 Widgets
desktop GUI (`vmforge-gui`). Safely creates, lists, starts, deletes, and
manages qcow2 snapshots and user-mode port forwarding with strict identifier
validation and shell-safe command construction.

## Features
- `create` — allocate VM config + qcow2 disk with RAM, vCPUs, ISO, and repeatable `--port-forward [tcp|udp/]HOST:GUEST`
- `list` / `info` / `delete` — manage VMs stored under `~/.vmforge/vms/` (override via `VMFORGE_HOME`)
- `start` — auto-detects `/dev/kvm`, configures VirtIO disk + networking, supports `--headless`, `--no-kvm`, and `--dry-run`
- `snapshot` — full lifecycle: `create`, `list`, `restore`, and `delete`
- **Qt6 Widgets GUI (`vmforge-gui`)**: VM inventory table, New VM dialog, Start/Stop via `QProcess` with live console, and snapshot toolbar

## Build
```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

### Build with Qt6 GUI
Requires `qt6-base-dev`.
```bash
cmake -S . -B build -DBUILD_GUI=ON
cmake --build build
./build/vmforge-gui
```

## License
MIT — see [LICENSE](LICENSE).
