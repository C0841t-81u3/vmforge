#include "mainwindow.hpp"

#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QSpinBox>
#include <QSplitter>
#include <QToolBar>
#include <QVBoxLayout>
#include <filesystem>

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle("vmforge — QEMU VM Manager");
    resize(1024, 680);

    auto* toolbar = addToolBar("VM Actions");
    toolbar->addAction("New VM", this, &MainWindow::onCreateVm);
    toolbar->addAction("Start", this, &MainWindow::onStartVm);
    toolbar->addAction("Stop", this, &MainWindow::onStopVm);
    toolbar->addSeparator();
    toolbar->addAction("Create Snapshot", this, &MainWindow::onSnapshotCreate);
    toolbar->addAction("Restore Snapshot", this, &MainWindow::onSnapshotRestore);
    toolbar->addAction("Delete Snapshot", this, &MainWindow::onSnapshotDelete);
    toolbar->addSeparator();
    toolbar->addAction("Delete VM", this, &MainWindow::onDeleteVm);
    toolbar->addAction("Refresh", this, &MainWindow::refreshTable);

    auto* splitter = new QSplitter(Qt::Vertical, this);
    table_ = new QTableWidget(0, 6, splitter);
    table_->setHorizontalHeaderLabels({"Name", "RAM (MB)", "vCPUs", "Disk", "Port Forwards", "Status"});
    table_->horizontalHeader()->setStretchLastSection(true);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);

    console_ = new QPlainTextEdit(splitter);
    console_->setReadOnly(true);
    splitter->setStretchFactor(0, 3);
    splitter->setStretchFactor(1, 1);
    setCentralWidget(splitter);

    refreshTable();
}

QString MainWindow::selectedVmName() const {
    auto items = table_->selectedItems();
    if (items.isEmpty()) return {};
    return table_->item(items.first()->row(), 0)->text();
}

void MainWindow::logLine(const QString& msg) {
    console_->appendPlainText(msg);
}

void MainWindow::refreshTable() {
    table_->setRowCount(0);
    for (const auto& vm : vmforge::listAllVms()) {
        int row = table_->rowCount();
        table_->insertRow(row);
        QString name = QString::fromStdString(vm.name);
        QStringList pfs;
        for (const auto& pf : vm.portForwards) {
            pfs << QString("%1/%2->%3").arg(QString::fromStdString(pf.proto)).arg(pf.hostPort).arg(pf.guestPort);
        }
        bool isRunning = running_.contains(name) && running_[name]->state() != QProcess::NotRunning;
        table_->setItem(row, 0, new QTableWidgetItem(name));
        table_->setItem(row, 1, new QTableWidgetItem(QString::number(vm.ramMb)));
        table_->setItem(row, 2, new QTableWidgetItem(QString::number(vm.cpus)));
        table_->setItem(row, 3, new QTableWidgetItem(QString::fromStdString(vm.diskSize)));
        table_->setItem(row, 4, new QTableWidgetItem(pfs.join(", ")));
        table_->setItem(row, 5, new QTableWidgetItem(isRunning ? "Running" : "Stopped"));
    }
}

void MainWindow::onCreateVm() {
    QDialog dlg(this);
    dlg.setWindowTitle("Create QEMU Virtual Machine");
    auto* form = new QFormLayout(&dlg);
    auto* nameEdit = new QLineEdit(&dlg);
    auto* ramSpin = new QSpinBox(&dlg);
    ramSpin->setRange(128, 65536);
    ramSpin->setValue(2048);
    auto* cpuSpin = new QSpinBox(&dlg);
    cpuSpin->setRange(1, 64);
    cpuSpin->setValue(2);
    auto* diskEdit = new QLineEdit("20G", &dlg);
    auto* isoEdit = new QLineEdit(&dlg);
    auto* pfEdit = new QLineEdit("2222:22", &dlg);

    form->addRow("VM Name:", nameEdit);
    form->addRow("RAM (MB):", ramSpin);
    form->addRow("vCPUs:", cpuSpin);
    form->addRow("Disk Size:", diskEdit);
    form->addRow("ISO Path (optional):", isoEdit);
    form->addRow("Port Forwards (comma-sep):", pfEdit);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    form->addRow(buttons);

    if (dlg.exec() != QDialog::Accepted) return;
    try {
        vmforge::VmConfig cfg;
        cfg.name = nameEdit->text().trimmed().toStdString();
        cfg.ramMb = ramSpin->value();
        cfg.cpus = cpuSpin->value();
        cfg.diskSize = diskEdit->text().trimmed().toStdString();
        cfg.isoPath = isoEdit->text().trimmed().toStdString();
        for (const auto& part : pfEdit->text().split(',', Qt::SkipEmptyParts)) {
            cfg.portForwards.push_back(vmforge::parsePortForward(part.trimmed().toStdString()));
        }
        vmforge::createVm(cfg, false);
        logLine("Created VM: " + QString::fromStdString(cfg.name));
        refreshTable();
    } catch (const std::exception& e) {
        QMessageBox::warning(this, "Create VM Failed", e.what());
    }
}

void MainWindow::onStartVm() {
    QString name = selectedVmName();
    if (name.isEmpty()) return;
    if (running_.contains(name) && running_[name]->state() != QProcess::NotRunning) {
        logLine(name + " is already running.");
        return;
    }
    try {
        auto cfg = vmforge::readConfig(name.toStdString());
        bool kvm = std::filesystem::exists("/dev/kvm");
        auto argv = vmforge::buildStartArgs(cfg, false, kvm);
        QString prog = QString::fromStdString(argv[0]);
        QStringList qargs;
        for (size_t i = 1; i < argv.size(); ++i) qargs << QString::fromStdString(argv[i]);

        auto* proc = new QProcess(this);
        connect(proc, &QProcess::readyReadStandardOutput, this, [this, proc]() {
            logLine(QString::fromUtf8(proc->readAllStandardOutput()).trimmed());
        });
        connect(proc, &QProcess::readyReadStandardError, this, [this, proc]() {
            logLine(QString::fromUtf8(proc->readAllStandardError()).trimmed());
        });
        connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
                [this, name](int code, QProcess::ExitStatus) {
                    logLine(QString("VM '%1' exited (code %2)").arg(name).arg(code));
                    refreshTable();
                });
        proc->start(prog, qargs);
        running_[name] = proc;
        logLine("Started VM: " + name);
        refreshTable();
    } catch (const std::exception& e) {
        QMessageBox::warning(this, "Start Failed", e.what());
    }
}

void MainWindow::onStopVm() {
    QString name = selectedVmName();
    if (!running_.contains(name)) return;
    running_[name]->terminate();
    logLine("Sent terminate signal to VM: " + name);
}

void MainWindow::onSnapshotCreate() {
    QString name = selectedVmName();
    if (name.isEmpty()) return;
    bool ok = false;
    QString snap = QInputDialog::getText(this, "Create Snapshot", "Snapshot name:", QLineEdit::Normal, "snap1", &ok);
    if (!ok || snap.isEmpty()) return;
    try {
        vmforge::snapshotCreate(name.toStdString(), snap.toStdString(), false);
        logLine("Snapshot created: " + name + "@" + snap);
    } catch (const std::exception& e) {
        QMessageBox::warning(this, "Snapshot Failed", e.what());
    }
}

void MainWindow::onSnapshotRestore() {
    QString name = selectedVmName();
    if (name.isEmpty()) return;
    bool ok = false;
    QString snap = QInputDialog::getText(this, "Restore Snapshot", "Snapshot name to restore:", QLineEdit::Normal, "", &ok);
    if (!ok || snap.isEmpty()) return;
    try {
        vmforge::snapshotRestore(name.toStdString(), snap.toStdString(), false);
        logLine("Snapshot restored: " + name + "@" + snap);
    } catch (const std::exception& e) {
        QMessageBox::warning(this, "Restore Failed", e.what());
    }
}

void MainWindow::onSnapshotDelete() {
    QString name = selectedVmName();
    if (name.isEmpty()) return;
    bool ok = false;
    QString snap = QInputDialog::getText(this, "Delete Snapshot", "Snapshot name to delete:", QLineEdit::Normal, "", &ok);
    if (!ok || snap.isEmpty()) return;
    try {
        vmforge::snapshotDelete(name.toStdString(), snap.toStdString(), false);
        logLine("Snapshot deleted: " + name + "@" + snap);
    } catch (const std::exception& e) {
        QMessageBox::warning(this, "Delete Snapshot Failed", e.what());
    }
}

void MainWindow::onDeleteVm() {
    QString name = selectedVmName();
    if (name.isEmpty()) return;
    if (QMessageBox::question(this, "Delete VM", "Delete VM '" + name + "' and its disk?") != QMessageBox::Yes) return;
    try {
        vmforge::deleteVm(name.toStdString());
        logLine("Deleted VM: " + name);
        refreshTable();
    } catch (const std::exception& e) {
        QMessageBox::warning(this, "Delete Failed", e.what());
    }
}
