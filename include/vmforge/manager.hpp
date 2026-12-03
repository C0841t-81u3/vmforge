#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace vmforge {

struct PortForward {
    int hostPort = 0;
    int guestPort = 0;
    std::string proto = "tcp";
};

struct VmConfig {
    std::string name;
    std::string diskSize = "20G";
    int ramMb = 2048;
    int cpus = 2;
    std::string isoPath;
    std::vector<PortForward> portForwards;
};

void validateIdentifier(const std::string& name, const std::string& fieldLabel);
void validateDiskSize(const std::string& diskSize);
PortForward parsePortForward(const std::string& spec);
std::string shellQuote(const std::string& arg);

std::filesystem::path vmRoot();
void writeConfig(const VmConfig& cfg);
VmConfig readConfig(const std::string& name);
std::vector<VmConfig> listAllVms();
void deleteVm(const std::string& name);

std::vector<std::string> buildStartArgs(const VmConfig& cfg, bool headless, bool enableKvm);
std::string buildShellCommand(const std::vector<std::string>& argv);

int createVm(const VmConfig& cfg, bool dryRun = false);
int startVm(const std::string& name, bool headless, bool forceNoKvm = false, bool dryRun = false);
int snapshotCreate(const std::string& name, const std::string& snapName, bool dryRun = false);
int snapshotList(const std::string& name, bool dryRun = false);
int snapshotRestore(const std::string& name, const std::string& snapName, bool dryRun = false);
int snapshotDelete(const std::string& name, const std::string& snapName, bool dryRun = false);

}  // namespace vmforge
