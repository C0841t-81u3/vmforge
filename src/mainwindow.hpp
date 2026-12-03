#pragma once

#include "vmforge/manager.hpp"

#include <QMainWindow>
#include <QMap>
#include <QPlainTextEdit>
#include <QProcess>
#include <QTableWidget>

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

private slots:
    void refreshTable();
    void onCreateVm();
    void onStartVm();
    void onStopVm();
    void onSnapshotCreate();
    void onSnapshotRestore();
    void onSnapshotDelete();
    void onDeleteVm();

private:
    QString selectedVmName() const;
    void logLine(const QString& msg);

    QTableWidget* table_ = nullptr;
    QPlainTextEdit* console_ = nullptr;
    QMap<QString, QProcess*> running_;
};
