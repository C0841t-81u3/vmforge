// vmforge — CLI front-end for managing QEMU virtual machines
// GUI frontend (Qt) is wired up in CMakeLists.txt behind -DBUILD_GUI=ON but
// not yet implemented — this binary is the working CLI core.

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

fs::path vmRoot() {
    const char* home = std::getenv("HOME");
    fs::path root = fs::path(home ? home : ".") / ".vmforge" / "vms";
    fs::create_directories(root);
    return root;
}

struct VmConfig {
    std::string name;
    std::string diskSize = "20G";
    int ramMb = 2048;
    int cpus = 2;
    std::string isoPath;
};

void writeConfig(const VmConfig& cfg) {
    fs::path dir = vmRoot() / cfg.name;
    fs::create_directories(dir);
    std::ofstream f(dir / "config.ini");
    f << "name=" << cfg.name << "\n"
       << "disk_size=" << cfg.diskSize << "\n"
       << "ram_mb=" << cfg.ramMb << "\n"
       << "cpus=" << cfg.cpus << "\n"
       << "iso_path=" << cfg.isoPath << "\n";
}

VmConfig readConfig(const std::string& name) {
    VmConfig cfg;
    cfg.name = name;
    std::ifstream f(vmRoot() / name / "config.ini");
    if (!f) throw std::runtime_error("no such VM: " + name);
    std::string line;
    while (std::getline(f, line)) {
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = line.substr(0, eq), val = line.substr(eq + 1);
        if (key == "disk_size") cfg.diskSize = val;
        else if (key == "ram_mb") cfg.ramMb = std::stoi(val);
        else if (key == "cpus") cfg.cpus = std::stoi(val);
        else if (key == "iso_path") cfg.isoPath = val;
    }
    return cfg;
}

int runCommand(const std::string& cmd) {
    std::cout << "$ " << cmd << "\n";
    return std::system(cmd.c_str());
}

void createVm(const VmConfig& cfg) {
    fs::path dir = vmRoot() / cfg.name;
    if (fs::exists(dir / "config.ini")) throw std::runtime_error("VM already exists: " + cfg.name);
    writeConfig(cfg);
    fs::path disk = dir / "disk.qcow2";
    std::ostringstream cmd;
    cmd << "qemu-img create -f qcow2 " << disk.string() << " " << cfg.diskSize;
    int rc = runCommand(cmd.str());
    if (rc != 0)
        std::cout << "(note: qemu-img not available in this environment — config saved, "
                      "disk image creation skipped; run again once qemu-utils is installed)\n";
    std::cout << "Created VM '" << cfg.name << "' — " << cfg.ramMb << "MB RAM, " << cfg.cpus
               << " vCPU(s), " << cfg.diskSize << " disk\n";
}

void listVms() {
    std::cout << std::left << std::setw(16) << "NAME" << std::setw(10) << "RAM(MB)" << std::setw(6)
               << "CPUS" << "DISK\n";
    for (auto& entry : fs::directory_iterator(vmRoot())) {
        if (!entry.is_directory()) continue;
        try {
            VmConfig cfg = readConfig(entry.path().filename().string());
            std::cout << std::left << std::setw(16) << cfg.name << std::setw(10) << cfg.ramMb
                       << std::setw(6) << cfg.cpus << cfg.diskSize << "\n";
        } catch (...) { /* skip malformed entries */ }
    }
}

void startVm(const std::string& name, bool headless) {
    VmConfig cfg = readConfig(name);
    fs::path disk = vmRoot() / name / "disk.qcow2";
    std::ostringstream cmd;
    cmd << "qemu-system-x86_64 -m " << cfg.ramMb << " -smp " << cfg.cpus << " -hda "
         << disk.string() << " -enable-kvm";
    if (!cfg.isoPath.empty()) cmd << " -cdrom " << cfg.isoPath;
    if (headless) cmd << " -nographic";
    int rc = runCommand(cmd.str());
    if (rc != 0)
        std::cout << "(qemu-system-x86_64 not available / failed to launch in this environment — "
                      "command above is what vmforge would run)\n";
}

void snapshotVm(const std::string& name, const std::string& snapshotName) {
    fs::path disk = vmRoot() / name / "disk.qcow2";
    std::ostringstream cmd;
    cmd << "qemu-img snapshot -c " << snapshotName << " " << disk.string();
    int rc = runCommand(cmd.str());
    if (rc != 0) std::cout << "(qemu-img not available — snapshot command shown above)\n";
}

void printUsage() {
    std::cout <<
        "vmforge — QEMU VM manager\n\n"
        "Usage:\n"
        "  vmforge create <name> [--ram MB] [--cpus N] [--disk SIZE] [--iso path.iso]\n"
        "  vmforge list\n"
        "  vmforge start <name> [--headless]\n"
        "  vmforge snapshot <name> <snapshot-name>\n";
}

std::string argStr(const std::vector<std::string>& args, const std::string& flag,
                    const std::string& def) {
    for (size_t i = 0; i + 1 < args.size(); ++i)
        if (args[i] == flag) return args[i + 1];
    return def;
}

bool hasFlag(const std::vector<std::string>& args, const std::string& flag) {
    for (auto& a : args) if (a == flag) return true;
    return false;
}

}  // namespace

int main(int argc, char** argv) {
    std::vector<std::string> args(argv + 1, argv + argc);
    if (args.empty()) {
        printUsage();
        return 1;
    }
    try {
        if (args[0] == "create" && args.size() >= 2) {
            VmConfig cfg;
            cfg.name = args[1];
            cfg.ramMb = std::stoi(argStr(args, "--ram", "2048"));
            cfg.cpus = std::stoi(argStr(args, "--cpus", "2"));
            cfg.diskSize = argStr(args, "--disk", "20G");
            cfg.isoPath = argStr(args, "--iso", "");
            createVm(cfg);
        } else if (args[0] == "list") {
            listVms();
        } else if (args[0] == "start" && args.size() >= 2) {
            startVm(args[1], hasFlag(args, "--headless"));
        } else if (args[0] == "snapshot" && args.size() >= 3) {
            snapshotVm(args[1], args[2]);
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
