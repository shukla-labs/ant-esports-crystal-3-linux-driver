// SPDX-License-Identifier: MIT
//
// ant_display - Linux driver for the Ant Esports Crystal 3 case temperature
// display (USB HID "HWCX USB Display", VID:PID 0145:1001).
//
// The display has no Linux support from the vendor. It shows whatever the host
// sends and blanks after ~2 seconds without updates, so this program sends a
// packet every second.
//
// Packet layout (64-byte HID output report):
//   byte 0  = 0x02 (command)
//   byte 1  = CPU temperature, deg C  -> shown in the display's CPU mode
//   byte 2  = GPU temperature, deg C  -> shown in the display's GPU mode
//   byte 3+ = 0 (non-zero values here change the decimal digit shown)
// AMB mode uses the display's own sensor. The button on the display switches
// modes internally and sends nothing to the host, so both values are always
// sent and the display picks one.

#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define VENDOR_ID  0x0145
#define PRODUCT_ID 0x1001

#define GPU_POLL_SECONDS        2   // nvidia-smi is slower than a sysfs read
#define GPU_RETRY_SECONDS      30   // back off when no NVIDIA GPU answers

// hwmon labels for the CPU package temperature, in order of preference:
// Intel coretemp, then AMD k10temp.
static const char *const CPU_LABELS[] = { "Package id 0", "Tctl", "Tdie" };

static int read_first_line(const char *path, char *buf, size_t size) {
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    int ok = fgets(buf, (int)size, f) != NULL;
    fclose(f);
    if (!ok) return -1;
    buf[strcspn(buf, "\n")] = 0;
    return 0;
}

// Find the display's hidraw node by USB vendor/product id.
static int find_hidraw(char *out, size_t size) {
    glob_t g;
    int found = -1;

    if (glob("/sys/class/hidraw/hidraw*", 0, NULL, &g) != 0)
        return -1;

    for (size_t i = 0; i < g.gl_pathc && found != 0; i++) {
        char path[512], buf[16];

        snprintf(path, sizeof(path), "%s/device/../../idVendor", g.gl_pathv[i]);
        if (read_first_line(path, buf, sizeof(buf)) != 0 ||
            strtol(buf, NULL, 16) != VENDOR_ID)
            continue;

        snprintf(path, sizeof(path), "%s/device/../../idProduct", g.gl_pathv[i]);
        if (read_first_line(path, buf, sizeof(buf)) != 0 ||
            strtol(buf, NULL, 16) != PRODUCT_ID)
            continue;

        const char *name = strrchr(g.gl_pathv[i], '/') + 1;
        snprintf(out, size, "/dev/%s", name);
        found = 0;
    }

    globfree(&g);
    return found;
}

// Find the hwmon temp*_input file for the CPU package temperature.
static int find_cpu_sensor(char *out, size_t size) {
    glob_t g;

    if (glob("/sys/class/hwmon/hwmon*/temp*_label", 0, NULL, &g) != 0)
        return -1;

    for (size_t l = 0; l < sizeof(CPU_LABELS) / sizeof(CPU_LABELS[0]); l++) {
        for (size_t i = 0; i < g.gl_pathc; i++) {
            char label[64];
            if (read_first_line(g.gl_pathv[i], label, sizeof(label)) != 0 ||
                strcmp(label, CPU_LABELS[l]) != 0)
                continue;

            // ".../tempN_label" -> ".../tempN_input"
            size_t len = strlen(g.gl_pathv[i]);
            if (len + 1 > size) continue;
            memcpy(out, g.gl_pathv[i], len - strlen("label"));
            strcpy(out + len - strlen("label"), "input");
            globfree(&g);
            return 0;
        }
    }

    globfree(&g);
    return -1;
}

// CPU package temperature in deg C, or -1. hwmon numbering can change across
// boots, so the sensor is looked up again whenever a read fails.
static int read_cpu_temp(void) {
    static char sensor[512];
    char buf[32];

    if (!sensor[0] && find_cpu_sensor(sensor, sizeof(sensor)) != 0)
        return -1;

    if (read_first_line(sensor, buf, sizeof(buf)) != 0) {
        sensor[0] = 0;
        return -1;
    }
    return atoi(buf) / 1000;
}

// NVIDIA GPU temperature in deg C, or -1.
static int read_gpu_temp(void) {
    FILE *fp = popen("nvidia-smi --query-gpu=temperature.gpu "
                     "--format=csv,noheader,nounits 2>/dev/null", "r");
    if (!fp) return -1;

    int temp = -1;
    if (fscanf(fp, "%d", &temp) != 1) temp = -1;
    pclose(fp);
    return temp;
}

static unsigned char clamp_byte(int t) {
    if (t < 0) return 0;
    if (t > 255) return 255;
    return (unsigned char)t;
}

static void usage(const char *prog) {
    printf("Usage: %s [-d /dev/hidrawN] [-n]\n"
           "  -d PATH  use this hidraw device instead of auto-detecting it\n"
           "  -n       dry run: print the temperatures, do not open the display\n",
           prog);
}

int main(int argc, char **argv) {
    char device[512] = "";
    int dry_run = 0, opt;

    while ((opt = getopt(argc, argv, "d:nh")) != -1) {
        switch (opt) {
        case 'd': snprintf(device, sizeof(device), "%s", optarg); break;
        case 'n': dry_run = 1; break;
        case 'h': usage(argv[0]); return 0;
        default:  usage(argv[0]); return 2;
        }
    }

    setvbuf(stdout, NULL, _IOLBF, 0);

    int fd = -1;
    if (!dry_run) {
        if (!device[0] && find_hidraw(device, sizeof(device)) != 0) {
            fprintf(stderr, "Display %04x:%04x not found. Is it connected?\n",
                    VENDOR_ID, PRODUCT_ID);
            return 1;
        }
        fd = open(device, O_WRONLY);
        if (fd < 0) {
            fprintf(stderr, "Cannot open %s: %s\n", device, strerror(errno));
            return 1;
        }
        printf("Sending CPU and GPU temperatures to %s\n", device);
    }

    int gpu = -1;
    time_t next_gpu_poll = 0;

    for (;;) {
        int cpu = read_cpu_temp();

        time_t now = time(NULL);
        if (now >= next_gpu_poll) {
            gpu = read_gpu_temp();
            next_gpu_poll = now + (gpu < 0 ? GPU_RETRY_SECONDS : GPU_POLL_SECONDS);
        }

        if (dry_run) {
            printf("CPU %d  GPU %d\n", cpu, gpu);
        } else {
            unsigned char packet[64] = { 0x02, clamp_byte(cpu), clamp_byte(gpu) };
            if (write(fd, packet, sizeof(packet)) < 0) {
                // Exit so systemd restarts the service and finds the device
                // again (a USB reset can renumber /dev/hidrawN).
                fprintf(stderr, "Write to %s failed: %s\n", device, strerror(errno));
                close(fd);
                return 1;
            }
        }

        sleep(1);
    }
}
