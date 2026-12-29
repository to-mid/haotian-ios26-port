#include <copyfile.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <unistd.h>

static int publish(const char *source, const char *filesystem)
{
    char staging[] = ".haotian-sensors.XXXXXX";
    struct stat info;
    if (strcmp(filesystem, "ramfs") || !mkdtemp(staging))
        return 1;
    char contents[1024];
    if (snprintf(contents, sizeof(contents), "%s/", source) >= (int)sizeof(contents))
        return 2;
    if (copyfile(contents, staging, NULL, COPYFILE_DATA | COPYFILE_RECURSIVE | COPYFILE_NOFOLLOW))
        return 2;
    const char *required[] = {
        "vendor/etc/sensors/sns_reg_config",
        "odm/etc/sensors/config/sm8750_default_sensors.json",
        "odm/etc/sensors/config/sm8750_lsm6dsv_0.json",
        "persist/sensors/registry/parsed_file_list.csv",
        "persist/sensors/registry/registry/sm8750_default_sensors.json.default_sensors.accel"
    };
    for (size_t index = 0; index < sizeof(required) / sizeof(required[0]); ++index) {
        char path[256];
        snprintf(path, sizeof(path), "%s/%s", staging, required[index]);
        if (lstat(path, &info) || !S_ISREG(info.st_mode) || !info.st_size)
            return 3;
    }
    if (renamex_np(staging, "annibale", RENAME_EXCL))
        return 4;
    return 0;
}

#ifndef SENSOR_STORE_TEST
int main(void)
{
    struct statfs volume;
    if (chdir("/private/var") || statfs(".", &volume))
        return 1;
    int result = publish("/annibale/sensor-store", volume.f_fstypename);
    printf("haotian: sensor store result=%d\n", result);
    return result;
}
#endif
