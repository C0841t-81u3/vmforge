#include "vmforge/manager.hpp"

#include <cassert>
#include <cstdlib>
#include <filesystem>
#include <iostream>

int main() {
    setenv("VMFORGE_HOME", "/tmp/vmforge_unit_test", 1);
    std::filesystem::remove_all("/tmp/vmforge_unit_test");

    // Security: path traversal & command injection rejection
    bool rejected = false;
    try { vmforge::validateIdentifier("../escape", "VM name"); } catch (...) { rejected = true; }
    assert(rejected);

    rejected = false;
    try { vmforge::validateIdentifier("vm;rm -rf /", "VM name"); } catch (...) { rejected = true; }
    assert(rejected);

    // Shell quoting safety
    assert(vmforge::shellQuote("a'b") == "'a'\\''b'");

    // Port forward parsing + config persistence + QEMU arg generation
    vmforge::VmConfig cfg;
    cfg.name = "devbox-01";
    cfg.ramMb = 4096;
    cfg.cpus = 4;
    cfg.diskSize = "32G";
    cfg.portForwards.push_back(vmforge::parsePortForward("2222:22"));
    cfg.portForwards.push_back(vmforge::parsePortForward("udp/5353:53"));

    assert(vmforge::createVm(cfg, /*dryRun=*/true) == 0);
    auto loaded = vmforge::readConfig("devbox-01");
    assert(loaded.ramMb == 4096 && loaded.cpus == 4 && loaded.portForwards.size() == 2);

    auto args = vmforge::buildStartArgs(loaded, true, false);
    std::string cmd = vmforge::buildShellCommand(args);
    assert(cmd.find("hostfwd=tcp::2222-:22,hostfwd=udp::5353-:53") != std::string::npos);
    assert(cmd.find("-nographic") != std::string::npos);

    assert(vmforge::snapshotCreate("devbox-01", "clean-install", true) == 0);
    assert(vmforge::snapshotRestore("devbox-01", "clean-install", true) == 0);
    assert(vmforge::snapshotDelete("devbox-01", "clean-install", true) == 0);

    vmforge::deleteVm("devbox-01");
    assert(vmforge::listAllVms().empty());
    std::filesystem::remove_all("/tmp/vmforge_unit_test");

    std::cout << "vmforge_tests: ALL PASSED\n";
    return 0;
}
