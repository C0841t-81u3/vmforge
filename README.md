# vmforge

A front-end for managing QEMU virtual machines from the command line —
create, list, start, and snapshot VMs without hand-typing long
`qemu-system-x86_64` invocations. The CLI is fully functional today,
verified end-to-end against real `qemu-img`; a Qt GUI frontend is the
next milestone.

## Features (CLI, working now)
- `create` — allocate a new VM config + qcow2 disk image (via `qemu-img`)
- `list` — show all configured VMs with their RAM/CPU/disk settings
- `start` — launch a VM via `qemu-system-x86_64` (KVM-accelerated,
  optional `--headless`)
- `snapshot` — create a qcow2 internal snapshot (via `qemu-img snapshot`)
- Per-VM config stored as plain text under `~/.vmforge/vms/<name>/`

## Build
Requires QEMU installed and on `PATH` (`apt install qemu-system-x86
qemu-utils`, or your distro's equivalent) — vmforge itself only needs the
C++ standard library to build; QEMU is invoked as an external process.
```bash
cmake -S . -B build
cmake --build build
./build/vmforge create myvm --ram 2048 --cpus 2 --disk 20G
./build/vmforge start myvm
```

### GUI build (in progress)
```bash
cmake -S . -B build -DBUILD_GUI=ON
```
This locates a real Qt6 install (`find_package(Qt6 COMPONENTS Widgets)`) —
Qt isn't fetched automatically like Dear ImGui, so install `qt6-base-dev`
(or the Qt6 SDK) first. The VM list / create-start toolbar itself is not
implemented yet — see the `TODO` in `CMakeLists.txt`.

## Usage
```bash
vmforge create <name> [--ram MB] [--cpus N] [--disk SIZE] [--iso path.iso]
vmforge list
vmforge start <name> [--headless]
vmforge snapshot <name> <snapshot-name>
```

## Roadmap
- [ ] Qt VM list view with start/stop/snapshot buttons
- [ ] Network/port-forwarding configuration per VM
- [ ] Snapshot restore and deletion commands

## License
MIT (suggested — add a LICENSE file before publishing).
# vmforge
