#include "main.h"
#include <cstring>
#include <iostream>
#include <fstream>
#include <unistd.h>
#include <filesystem>
#include "utils/sudoHelper.hpp"
#include "utils/ecUtil.hpp"
#include "utils/gpuUtil.hpp"

using namespace std;

static void checkOnlineStatus(const slint::ComponentHandle<MainWindow> &ui) {
    thread([app_handle = slint::ComponentWeakHandle(ui)]() {
        const int result = readEc(0x0741);
        bool onlineStatus = result == 0x81 || result == 0x1;
        slint::invoke_from_event_loop([app_handle, onlineStatus]() {
            if (auto strong_app = app_handle.lock()) {
                (*strong_app)->set_onlineStatus(onlineStatus);
            }
        });
    }).detach();
}

static void checkGpu(const slint::ComponentHandle<MainWindow> &ui) {
    thread([app_handle = slint::ComponentWeakHandle(ui)] {
        int result = getGpuStatus();
        slint::invoke_from_event_loop([app_handle, result] {
            if (auto strong_app = app_handle.lock()) {
                (*strong_app)->set_nvidiaStatus(result);
            }
        });
    }).detach();
}

static void checkGpuAfterReboot(const slint::ComponentHandle<MainWindow> &ui) {
    thread([app_handle = slint::ComponentWeakHandle(ui)] {
        int result = getGpuAfterReboot();
        slint::invoke_from_event_loop([app_handle, result] {
            if (auto strong_app = app_handle.lock()) {
                (*strong_app)->set_nvidiaStatusAfterReboot(result);
                (*strong_app)->set_gpuRadioGroupEnabled(true);
            }
        });
    }).detach();
}

static void checkPerfMode(const slint::ComponentHandle<MainWindow> &ui) {
    thread([app_handle = slint::ComponentWeakHandle(ui)]() {
        int result = readEc(0x0751);
        int resultWild = readEc(0x0728);
        int resultCustom = readEc(0x0727);
        int perfMode = -1;
        if (result == 0xa0) perfMode = 0;
        else if (result == 0x0) perfMode = 1;
        else if (result == 0x10) {
            perfMode = 2;
            if (resultWild == 0x1) perfMode = 3;
            else if (resultWild == 0x0) perfMode = 4;
        }
        if (resultCustom == 0x40) perfMode = 5;
        slint::invoke_from_event_loop([app_handle, perfMode]() {
            if (auto strong_app = app_handle.lock()) {
                (*strong_app)->set_perfMode(perfMode);
                (*strong_app)->set_modeRadioGroupEnabled(true);
                (*strong_app)->set_initialized(true);
            }
        });
    }).detach();
}

static void checkChargeLimit(const slint::ComponentHandle<MainWindow> &ui) {
    thread([app_handle = slint::ComponentWeakHandle(ui)]() {
        int status = readEc(0x0770);
        int limit = readEc(0x07b9);
        bool enabled = (status == 0x04);
        string limitText = (limit >= 0 && limit <= 100) ? to_string(limit) : "";
        slint::invoke_from_event_loop([app_handle, enabled, limitText]() {
            if (auto strong_app = app_handle.lock()) {
                (*strong_app)->set_chargeLimitEnabled(enabled);
                (*strong_app)->set_chargeLimitText(slint::SharedString(limitText.c_str()));
            }
        });
    }).detach();
}

static void checkFan(const slint::ComponentHandle<MainWindow> &ui) {
    thread([app_handle = slint::ComponentWeakHandle(ui)] {
        while (true) {
            string result;
            int cpuFanRatio = readEc(0x075B);
            int gpuFanRatio = readEc(0x075C);
            int cpuFan = readEc(0x0464, 0x0465);
            int gpuFan = readEc(0x046C, 0x046B);

            slint::invoke_from_event_loop([app_handle, cpuFanRatio,gpuFanRatio,cpuFan,gpuFan]() {
                if (auto strong_app = app_handle.lock()) {
                    (*strong_app)->set_cpuFanRatio(cpuFanRatio / 2.0);
                    (*strong_app)->set_gpuFanRatio(gpuFanRatio / 2.0);
                    (*strong_app)->set_cpuFan(cpuFan);
                    (*strong_app)->set_gpuFan(gpuFan);
                }
            });
            sleep(1);
        }
    }).detach();
}


int main(const int argc, char *argv[]) {
    // 如果包含 --root-daemon 参数, 则启动特权命令执行器, 不启动 UI
    if (argc > 1 && strcmp(argv[1], "--root-daemon") == 0) {
        return run_as_root_daemon();
    }
    auto ui = MainWindow::create();

    // 启动时执行
    checkOnlineStatus(ui);
    checkGpu(ui);
    checkGpuAfterReboot(ui);
    checkPerfMode(ui);
    checkChargeLimit(ui);
    checkFan(ui);

    const fs::path acpiCallFile = "/proc/acpi/call";
    if (!fs::exists(acpiCallFile)) ui->set_show_acpi_call_alert(true);

    ui->on_onlineStatusToggled([ui](bool i) {
        if (i) writeEc(0x0741, 0x1);
        else writeEc(0x0741, 0x0);
        checkOnlineStatus(ui);
    });

    ui->on_gpuToggled([ui](const int i) {
        if (i == 1)
            root_system("python3 -c '"
                "import os, subprocess; "
                "p = \"/sys/firmware/efi/efivars/OemMagicVariable-9f33f85c-13ca-4fd1-9c4a-96217722c593\"; "
                "data = bytearray(open(p, \"rb\").read()); "
                "data[0x66] = 0x01; "
                "subprocess.run([\"chattr\", \"-i\", p]); "
                "fd = os.open(p, os.O_WRONLY); "
                "os.write(fd, data); "
                "os.close(fd)"
                "'");
        else if (i == 0)
            root_system("python3 -c '"
                "import os, subprocess; "
                "p = \"/sys/firmware/efi/efivars/OemMagicVariable-9f33f85c-13ca-4fd1-9c4a-96217722c593\"; "
                "data = bytearray(open(p, \"rb\").read()); "
                "data[0x66] = 0x00; "
                "subprocess.run([\"chattr\", \"-i\", p]); "
                "fd = os.open(p, os.O_WRONLY); "
                "os.write(fd, data); "
                "os.close(fd)"
                "'");
        else
            root_system("python3 -c '"
                "import os, subprocess; "
                "p = \"/sys/firmware/efi/efivars/OemMagicVariable-9f33f85c-13ca-4fd1-9c4a-96217722c593\"; "
                "data = bytearray(open(p, \"rb\").read()); "
                "data[0x66] = 0x02; "
                "subprocess.run([\"chattr\", \"-i\", p]); "
                "fd = os.open(p, os.O_WRONLY); "
                "os.write(fd, data); "
                "os.close(fd)"
                "'");
        checkGpuAfterReboot(ui);
        ui->set_show_reboot_alert(true);
    });

    ui->on_perfModeChange([ui](const int i) {
        cout << i << endl;
        if (i == 5) writeEc(0x0727, 0x40);
        else {
            writeEc(0x0727, 0x0);
            if (i == 0) writeEc(0x0751, 0xa0);
            else if (i == 1) writeEc(0x0751, 0x0);
            else if (i >= 2 && i < 5) {
                writeEc(0x0751, 0x10);
                if (i == 3) writeEc(0x0728, 0x1);
                else if (i == 4) writeEc(0x0728, 0x0);
            }
        }
        checkPerfMode(ui);
    });

    ui->on_chargeLimitToggled([ui](bool enable, const slint::SharedString &text) {
        if (enable) {
            int limit = 0;
            try {
                limit = stoi(string(text.data()));
            } catch (...) {
                limit = 0;
            }
            if (limit < 0) limit = 0;
            else if (limit > 100) limit = 100;
            writeEc(0x07b9, limit);
            writeEc(0x0770, 0x04);
        } else {
            writeEc(0x07b9, 0x0);
            writeEc(0x0770, 0xff);
        }
        checkChargeLimit(ui);
    });

    ui->on_reboot([ui] {
        system("reboot");
    });

    ui->run();
    return 0;
}
