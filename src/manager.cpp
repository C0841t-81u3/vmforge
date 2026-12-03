#include "vmforge/manager.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace fs = std::filesystem;

namespace vmforge {

void validateIdentifier(const std::string& name, const std::string& fieldLabel) {
    if (name.empty() || name.size() > 64) {
        throw std::runtime_error(fieldLabel + " must be 1..64 characters");
    }
    if (name == "." || name == ".." || name.find("..") != std::string::npos) {
        throw std::runtime_error("invalid " + fieldLabel + " (path traversal not allowed): " + name);
    }
    for (unsigned char c : name) {
        if (!(std::isalnum(c) || c == '-' || c == '_' || c == '.')) {
            throw std::runtime_error("invalid character in " + fieldLabel +
                                     " (allowed: A-Z, a-z, 0-9, '-', '_', '.'): " + name);
        }
    }
}

void validateDiskSize(const std::string& diskSize) {
    if (diskSize.size() < 2) throw std::runtime_error("invalid disk size (e.g., 20G, 512M): " + diskSize);
    char suffix = static_cast<char>(std::toupper(static_cast<unsigned char>(diskSize.back())));
    if (suffix != 'K' && suffix != 'M' && suffix != 'G' && suffix != 'T') {
        throw std::runtime_error("disk size must end with K, M, G, or T: " + diskSize);
    }
    for (size_t i = 0; i + 1 < diskSize.size(); ++i) {
        if (!std::isdigit(static_cast<unsigned char>(diskSize[i]))) {
            throw std::runtime_error("invalid numeric disk size: " + diskSize);
        }
    }
}

PortForward parsePortForward(const std::string& spec) {
    PortForward pf;
    std::string body = spec;
    auto slash = spec.find('/');
    if (slash != std::string::npos) {
        pf.proto = spec.substr(0, slash);
        body = spec.substr(slash + 1);
        if (pf.proto != "tcp" && pf.proto != "udp") {
            throw std::runtime_error("port forward protocol must be tcp or udp: " + spec);
        }
    }
    auto colon = body.find(':');
    if (colon == std::string::npos) {
        throw std::runtime_error("port forward must be [tcp|udp/]hostPort:guestPort: " + spec);
    }
    pf.hostPort = std::stoi(body.substr(0, colon));
    pf.guestPort = std::stoi(body.substr(colon + 1));
    if (pf.hostPort < 1 || pf.hostPort > 65535 || pf.guestPort < 1 || pf.guestPort > 65535) {
        throw std::runtime_error("port numbers must be in 1..65535: " + spec);
    }
    return pf;
}

std::string shellQuote(const std::string& arg) {
    std::string out = "'";
    for (char c : arg) {
        if (c == '\'') out += "'\\''";
        else out += c;
    }
    out += "'";
    return out;
}

fs::path vmRoot() {
    const char* overrideRoot = std::getenv("VMFORGE_HOME");
    fs::path root;
    if (overrideRoot && overrideRoot[0] != '\0') {
        root = fs::path(overrideRoot) / "vms";
    } else {
        const char* home = std::getenv("HOME");
        root = fs::path(home ? home : ".") / ".vmforge" / "vms";
    }
    fs::create_directories(root);
    return root;
}

void writeConfig(const VmConfig& cfg) {
    validateIdentifier(cfg.name, "VM name");
    validateDiskSize(cfg.diskSize);
    if (cfg.ramMb < 64) throw std::runtime_error("RAM must be >= 64 MB");
    if (cfg.cpus < 1 || cfg.cpus > 256) throw std::runtime_error("CPUs must be in 1..256");

    fs::path dir = vmRoot() / cfg.name;
    fs::create_directories(dir);
    std::ofstream f(dir / "config.ini", std::ios::trunc);
    if (!f) throw std::runtime_error("cannot write config for VM: " + cfg.name);
    f << "name=" << cfg.name << "\n"
      << "disk_size=" << cfg.diskSize << "\n"
      << "ram_mb=" << cfg.ramMb << "\n"
      << "cpus=" << cfg.cpus << "\n"
      << "iso_path=" << cfg.isoPath << "\n";
    for (const auto& pf : cfg.portForwards) {
        f << "port_forward=" << pf.proto << "/" << pf.hostPort << ":" << pf.guestPort << "\n";
    }
    f.flush();
    if (!f.good()) throw std::runtime_error("failed writing config for VM: " + cfg.name);
}

VmConfig readConfig(const std::string& name) {
    validateIdentifier(name, "VM name");
    VmConfig cfg;
    cfg.name = name;
    std::ifstream f(vmRoot() / name / "config.ini");
    if (!f) throw std::runtime_error("no such VM: " + name);
    std::string line;
    while (std::getline(f, line)) {
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = line.substr(0, eq);
        std::string val = line.substr(eq + 1);
        if (key == "disk_size") cfg.diskSize = val;
        else if (key == "ram_mb") cfg.ramMb = std::stoi(val);
        else if (key == "cpus") cfg.cpus = std::stoi(val);
        else if (key == "iso_path") cfg.isoPath = val;
        else if (key == "port_forward" && !val.empty()) cfg.portForwards.push_back(parsePortForward(val));
    }
    return cfg;
}

std::vector<VmConfig> listAllVms() {
    std::vector<VmConfig> vms;
    for (const auto& entry : fs::directory_iterator(vmRoot())) {
        if (!entry.is_directory()) continue;
        try {
            vms.push_back(readConfig(entry.path().filename().string()));
        } catch (...) {}
    }
    std::sort(vms.begin(), vms.end(),
              [](const VmConfig& a, const VmConfig& b) { return a.name < b.name; });
    return vms;
}

void deleteVm(const std::string& name) {
    validateIdentifier(name, "VM name");
    fs::path dir = vmRoot() / name;
    if (!fs::exists(dir)) throw std::runtime_error("no such VM: " + name);
    fs::remove_all(dir);
}

std::vector<std::string> buildStartArgs(const VmConfig& cfg, bool headless, bool enableKvm) {
    fs::path disk = vmRoot() / cfg.name / "disk.qcow2";
    std::vector<std::string> argv = {
        "qemu-system-x86_64",
        "-name", cfg.name,
        "-m", std::to_string(cfg.ramMb),
        "-smp", std::to_string(cfg.cpus),
        "-drive", "file=" + disk.string() + ",format=qcow2,if=virtio"
    };
    if (enableKvm) argv.push_back("-enable-kvm");
    if (!cfg.isoPath.empty()) {
        argv.push_back("-cdrom");
        argv.push_back(cfg.isoPath);
    }
    if (!cfg.portForwards.empty()) {
        std::ostringstream netdev;
        netdev << "user,id=net0";
        for (const auto& pf : cfg.portForwards) {
            netdev << ",hostfwd=" << pf.proto << "::" << pf.hostPort << "-:" << pf.guestPort;
        }
        argv.push_back("-netdev");
        argv.push_back(netdev.str());
        argv.push_back("-device");
        argv.push_back("virtio-net-pci,netdev=net0");
    }
    if (headless) argv.push_back("-nographic");
    return argv;
}

std::string buildShellCommand(const std::vector<std::string>& argv) {
    std::ostringstream oss;
    for (size_t i = 0; i < argv.size(); ++i) {
        if (i > 0) oss << ' ';
        oss << shellQuote(argv[i]);
    }
    return oss.str();
}

namespace {
int execSafe(const std::vector<std::string>& argv, bool dryRun) {
    std::string cmd = buildShellCommand(argv);
    std::cout << "$ " << cmd << "\n";
    if (dryRun) return 0;
    return std::system(cmd.c_str());
}
}  // namespace

int createVm(const VmConfig& cfg, bool dryRun) {
    validateIdentifier(cfg.name, "VM name");
    fs::path dir = vmRoot() / cfg.name;
    if (fs::exists(dir / "config.ini")) throw std::runtime_error("VM already exists: " + cfg.name);
    writeConfig(cfg);
    fs::path disk = dir / "disk.qcow2";
    return execSafe({"qemu-img", "create", "-f", "qcow2", disk.string(), cfg.diskSize}, dryRun);
}

int startVm(const std::string& name, bool headless, bool forceNoKvm, bool dryRun) {
    VmConfig cfg = readConfig(name);
    bool kvmAvailable = !forceNoKvm && fs::exists("/dev/kvm");
    auto argv = buildStartArgs(cfg, headless, kvmAvailable);
    return execSafe(argv, dryRun);
}

int snapshotCreate(const std::string& name, const std::string& snapName, bool dryRun) {
    (void)readConfig(name);
    validateIdentifier(snapName, "snapshot name");
    fs::path disk = vmRoot() / name / "disk.qcow2";
    return execSafe({"qemu-img", "snapshot", "-c", snapName, disk.string()}, dryRun);
}

int snapshotList(const std::string& name, bool dryRun) {
    (void)readConfig(name);
    fs::path disk = vmRoot() / name / "disk.qcow2";
    return execSafe({"qemu-img", "snapshot", "-l", disk.string()}, dryRun);
}

int snapshotRestore(const std::string& name, const std::string& snapName, bool dryRun) {
    (void)readConfig(name);
    validateIdentifier(snapName, "snapshot name");
    fs::path disk = vmRoot() / name / "disk.qcow2";
    return execSafe({"qemu-img", "snapshot", "-a", snapName, disk.string()}, dryRun);
}

int snapshotDelete(const std::string& name, const std::string& snapName, bool dryRun) {
    (void)readConfig(name);
    validateIdentifier(snapName, "snapshot name");
    fs::path disk = vmRoot() / name / "disk.qcow2";
    return execSafe({"qemu-img", "snapshot", "-d", snapName, disk.string()}, dryRun);
}

}  // namespace vmforge
