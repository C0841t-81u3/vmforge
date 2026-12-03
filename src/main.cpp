// vmforge — CLI front-end for managing QEMU virtual machines

#include "vmforge/manager.hpp"

#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

std::string argStr(const std::vector<std::string>& args, const std::string& flag, const std::string& def) {
    for (size_t i = 0; i + 1 < args.size(); ++i)
        if (args[i] == flag) return args[i + 1];
    return def;
}

bool hasFlag(const std::vector<std::string>& args, const std::string& flag) {
    for (const auto& a : args) if (a == flag) return true;
    return false;
}

void printUsage() {
    std::cout <<
        "vmforge — QEMU VM manager\n\n"
        "Usage:\n"
        "  vmforge create <name> [--ram MB] [--cpus N] [--disk SIZE] [--iso path.iso]\n"
        "                        [--port-forward [tcp|udp/]HOST:GUEST] [--dry-run]\n"
        "  vmforge list\n"
        "  vmforge info <name>\n"
        "  vmforge start <name> [--headless] [--no-kvm] [--dry-run]\n"
        "  vmforge delete <name>\n"
        "  vmforge snapshot create <name> <snap> [--dry-run]\n"
        "  vmforge snapshot list <name> [--dry-run]\n"
        "  vmforge snapshot restore <name> <snap> [--dry-run]\n"
        "  vmforge snapshot delete <name> <snap> [--dry-run]\n"
        "  vmforge snapshot <name> <snap>          (shorthand for snapshot create)\n";
}

}  // namespace

int main(int argc, char** argv) {
    std::vector<std::string> args(argv + 1, argv + argc);
    if (args.empty() || args[0] == "--help" || args[0] == "-h") {
        printUsage();
        return args.empty() ? 1 : 0;
    }

    bool dryRun = hasFlag(args, "--dry-run");
    try {
        if (args[0] == "create" && args.size() >= 2) {
            vmforge::VmConfig cfg;
            cfg.name = args[1];
            cfg.ramMb = std::stoi(argStr(args, "--ram", "2048"));
            cfg.cpus = std::stoi(argStr(args, "--cpus", "2"));
            cfg.diskSize = argStr(args, "--disk", "20G");
            cfg.isoPath = argStr(args, "--iso", "");
            for (size_t i = 2; i + 1 < args.size(); ++i) {
                if (args[i] == "--port-forward") {
                    cfg.portForwards.push_back(vmforge::parsePortForward(args[i + 1]));
                }
            }
            int rc = vmforge::createVm(cfg, dryRun);
            if (rc != 0) std::cout << "(qemu-img returned non-zero; VM config was saved)\n";
            std::cout << "Created VM '" << cfg.name << "' — " << cfg.ramMb << "MB RAM, "
                      << cfg.cpus << " vCPU(s), " << cfg.diskSize << " disk\n";
        } else if (args[0] == "list") {
            auto vms = vmforge::listAllVms();
            std::cout << std::left << std::setw(18) << "NAME" << std::setw(10) << "RAM(MB)"
                      << std::setw(6) << "CPUS" << std::setw(8) << "DISK" << "PORT FORWARDS\n";
            for (const auto& cfg : vms) {
                std::cout << std::left << std::setw(18) << cfg.name << std::setw(10) << cfg.ramMb
                          << std::setw(6) << cfg.cpus << std::setw(8) << cfg.diskSize;
                for (size_t i = 0; i < cfg.portForwards.size(); ++i) {
                    if (i) std::cout << ", ";
                    std::cout << cfg.portForwards[i].proto << "/" << cfg.portForwards[i].hostPort
                              << "->" << cfg.portForwards[i].guestPort;
                }
                std::cout << "\n";
            }
        } else if (args[0] == "info" && args.size() >= 2) {
            auto cfg = vmforge::readConfig(args[1]);
            std::cout << "Name          : " << cfg.name << "\n";
            std::cout << "RAM           : " << cfg.ramMb << " MB\n";
            std::cout << "vCPUs         : " << cfg.cpus << "\n";
            std::cout << "Disk Size     : " << cfg.diskSize << "\n";
            std::cout << "ISO           : " << (cfg.isoPath.empty() ? "(none)" : cfg.isoPath) << "\n";
            std::cout << "Port Forwards : " << cfg.portForwards.size() << "\n";
            for (const auto& pf : cfg.portForwards) {
                std::cout << "  - " << pf.proto << " host:" << pf.hostPort << " -> guest:" << pf.guestPort << "\n";
            }
        } else if (args[0] == "start" && args.size() >= 2) {
            int rc = vmforge::startVm(args[1], hasFlag(args, "--headless"), hasFlag(args, "--no-kvm"), dryRun);
            if (rc != 0) std::cout << "(qemu-system-x86_64 exited with code " << rc << ")\n";
        } else if (args[0] == "delete" && args.size() >= 2) {
            vmforge::deleteVm(args[1]);
            std::cout << "Deleted VM '" << args[1] << "'\n";
        } else if (args[0] == "snapshot" && args.size() >= 3) {
            if (args[1] == "create" && args.size() >= 4) {
                vmforge::snapshotCreate(args[2], args[3], dryRun);
            } else if (args[1] == "list" && args.size() >= 3) {
                vmforge::snapshotList(args[2], dryRun);
            } else if (args[1] == "restore" && args.size() >= 4) {
                vmforge::snapshotRestore(args[2], args[3], dryRun);
            } else if (args[1] == "delete" && args.size() >= 4) {
                vmforge::snapshotDelete(args[2], args[3], dryRun);
            } else {
                vmforge::snapshotCreate(args[1], args[2], dryRun);
            }
        } else {
            printUsage();
            return 1;
        }
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
