/*
 * fat_dev.c
 *
 * Loosely based on ff_dev.c from libusbhsfs.
 *
 * Copyright (c) 2020-2026, DarkMatterCore <pabloacurielz@gmail.com>.
 *
 * This file is part of nxdumptool (https://github.com/DarkMatterCore/nxdumptool).
 *
 * nxdumptool is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * nxdumptool is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include <core/nxdt_utils.h>
#include <core/devoptab/nxdt_devoptab.h>
#include <core/devoptab/ro_dev.h>

#define FAT_DEV_INIT_FILE_VARS  DEVOPTAB_INIT_FILE_VARS(FFFIL)
#define FAT_DEV_INIT_DIR_VARS   DEVOPTAB_INIT_DIR_VARS(FFDIR)
#define FAT_DEV_INIT_FS_ACCESS  DEVOPTAB_DECL_FS_CTX(FATFS)

static int       fatdev_open(struct _reent *r, void *fd, const char *path, int flags, int mode);
static int       fatdev_close(struct _reent *r, void *fd);
static ssize_t   fatdev_read(struct _reent *r, void *fd, char *ptr, size_t len);
static off_t     fatdev_seek(struct _reent *r, void *fd, off_t pos, int dir);
static int       fatdev_stat(struct _reent *r, const char *file, struct stat *st);
static DIR_ITER* fatdev_diropen(struct _reent *r, DIR_ITER *dirState, const char *path);
static int       fatdev_dirreset(struct _reent *r, DIR_ITER *dirState);
static int       fatdev_dirnext(struct _reent *r, DIR_ITER *dirState, char *filename, struct stat *filestat);
static int       fatdev_dirclose(struct _reent *r, DIR_ITER *dirState);
static int       fatdev_statvfs(struct _reent *r, const char *path, struct statvfs *buf);

static const char *fatdev_get_fixed_path(struct _reent *r, const char *path, FATFS *fatfs);

static void fatdev_fill_stat(struct stat *st, const FILINFO *info);

static void fatdev_time_fat2posix(const WORD fat_date, const WORD fat_time, time_t *out_posix_ts);

static int fatdev_translate_error(FRESULT res);

__thread char g_fatDevicePathBuffer[FS_MAX_PATH] = {0};

static const devoptab_t fatdev_devoptab = {
    .name         = NULL,
    .structSize   = sizeof(FFFIL),
    .open_r       = fatdev_open,
    .close_r      = fatdev_close,
    .write_r      = rodev_write,
    .read_r       = fatdev_read,
    .seek_r       = fatdev_seek,
    .fstat_r      = rodev_fstat,
    .stat_r       = fatdev_stat,
    .link_r       = rodev_link,
    .unlink_r     = rodev_unlink,
    .chdir_r      = rodev_chdir,
    .rename_r     = rodev_rename,
    .mkdir_r      = rodev_mkdir,
    .dirStateSize = sizeof(FFDIR),
    .diropen_r    = fatdev_diropen,
    .dirreset_r   = fatdev_dirreset,
    .dirnext_r    = fatdev_dirnext,
    .dirclose_r   = fatdev_dirclose,
    .statvfs_r    = fatdev_statvfs,
    .ftruncate_r  = rodev_ftruncate,
    .fsync_r      = rodev_fsync,
    .deviceData   = NULL,
    .chmod_r      = rodev_chmod,
    .fchmod_r     = rodev_fchmod,
    .rmdir_r      = rodev_rmdir,
    .lstat_r      = fatdev_stat,
    .utimes_r     = rodev_utimes,
    .fpathconf_r  = rodev_fpathconf,
    .pathconf_r   = rodev_pathconf,
    .symlink_r    = rodev_symlink,
    .readlink_r   = rodev_readlink
};

const devoptab_t *fatdev_get_devoptab()
{
    return &fatdev_devoptab;
}

static int fatdev_open(struct _reent *r, void *fd, const char *path, int flags, int mode)
{
    NX_IGNORE_ARG(mode);

    BYTE fatdev_flags = (FA_READ | FA_OPEN_EXISTING);
    FRESULT res = FR_OK;

    FAT_DEV_INIT_FILE_VARS;
    FAT_DEV_INIT_FS_ACCESS;

    if ((flags & (O_WRONLY | O_RDWR | O_APPEND | O_CREAT | O_TRUNC | O_EXCL))) DEVOPTAB_SET_ERROR_AND_EXIT(EROFS);

    if (!(path = fatdev_get_fixed_path(r, path, fs_ctx))) DEVOPTAB_EXIT;

    memset(file, 0, sizeof(FFFIL));

    res = f_open(file, path, fatdev_flags);
    if (res != FR_OK) DEVOPTAB_SET_ERROR(fatdev_translate_error(res));

end:
    DEVOPTAB_DEINIT_VARS;
    DEVOPTAB_RETURN_INT(0);
}

static int fatdev_close(struct _reent *r, void *fd)
{
    FRESULT res = FR_OK;

    FAT_DEV_INIT_FILE_VARS;

    res = f_close(file);
    if (res != FR_OK) DEVOPTAB_SET_ERROR_AND_EXIT(fatdev_translate_error(res));

    memset(file, 0, sizeof(FFFIL));

end:
    DEVOPTAB_DEINIT_VARS;
    DEVOPTAB_RETURN_INT(0);
}

static ssize_t fatdev_read(struct _reent *r, void *fd, char *ptr, size_t len)
{
    UINT br = 0;
    FRESULT res = FR_OK;

    FAT_DEV_INIT_FILE_VARS;

    if (!ptr || !len) DEVOPTAB_SET_ERROR_AND_EXIT(EINVAL);

    if (!(file->flag & FA_READ)) DEVOPTAB_SET_ERROR_AND_EXIT(EBADF);

    res = f_read(file, ptr, (UINT)len, &br);
    if (res != FR_OK) DEVOPTAB_SET_ERROR(fatdev_translate_error(res));

end:
    DEVOPTAB_DEINIT_VARS;
    DEVOPTAB_RETURN_INT((ssize_t)br);
}

static off_t fatdev_seek(struct _reent *r, void *fd, off_t pos, int dir)
{
    off_t offset = 0;
    FRESULT res = FR_OK;

    FAT_DEV_INIT_FILE_VARS;

    switch(dir)
    {
        case SEEK_SET:
            break;
        case SEEK_CUR:
            offset = (off_t)f_tell(file);
            break;
        case SEEK_END:
            offset = (off_t)f_size(file);
            break;
        default:
            DEVOPTAB_SET_ERROR_AND_EXIT(EINVAL);
    }

    if (pos < 0 && offset < -pos) DEVOPTAB_SET_ERROR_AND_EXIT(EINVAL);

    offset += pos;

    if (offset > (off_t)f_size(file)) DEVOPTAB_SET_ERROR_AND_EXIT(EOVERFLOW);

    res = f_lseek(file, (FSIZE_t)offset);
    if (res != FR_OK) DEVOPTAB_SET_ERROR(fatdev_translate_error(res));

end:
    DEVOPTAB_DEINIT_VARS;
    DEVOPTAB_RETURN_INT(offset);
}

static int fatdev_stat(struct _reent *r, const char *file, struct stat *st)
{
    FILINFO info = {0};
    FRESULT res = FR_OK;

    DEVOPTAB_INIT_VARS;
    FAT_DEV_INIT_FS_ACCESS;

    if (!st) DEVOPTAB_SET_ERROR_AND_EXIT(EINVAL);

    if (!(file = fatdev_get_fixed_path(r, file, fs_ctx))) DEVOPTAB_EXIT;

    res = f_stat(file, &info);
    if (res != FR_OK) DEVOPTAB_SET_ERROR_AND_EXIT(fatdev_translate_error(res));

    fatdev_fill_stat(st, &info);

end:
    DEVOPTAB_DEINIT_VARS;
    DEVOPTAB_RETURN_INT(0);
}

static DIR_ITER *fatdev_diropen(struct _reent *r, DIR_ITER *dirState, const char *path)
{
    FRESULT res = FR_OK;
    DIR_ITER *ret = NULL;

    FAT_DEV_INIT_DIR_VARS;
    FAT_DEV_INIT_FS_ACCESS;

    if (!(path = fatdev_get_fixed_path(r, path, fs_ctx))) DEVOPTAB_EXIT;

    memset(dir, 0, sizeof(FFDIR));

    res = f_opendir(dir, path);
    if (res != FR_OK) DEVOPTAB_SET_ERROR_AND_EXIT(fatdev_translate_error(res));

    ret = dirState;

end:
    DEVOPTAB_DEINIT_VARS;
    DEVOPTAB_RETURN_PTR(ret);
}

static int fatdev_dirreset(struct _reent *r, DIR_ITER *dirState)
{
    FRESULT res = FR_OK;

    FAT_DEV_INIT_DIR_VARS;

    res = f_rewinddir(dir);
    if (res != FR_OK) DEVOPTAB_SET_ERROR(fatdev_translate_error(res));

end:
    DEVOPTAB_DEINIT_VARS;
    DEVOPTAB_RETURN_INT(0);
}

static int fatdev_dirnext(struct _reent *r, DIR_ITER *dirState, char *filename, struct stat *filestat)
{
    FILINFO info = {0};
    FRESULT res = FR_OK;

    FAT_DEV_INIT_DIR_VARS;

    if (!filename || !filestat) DEVOPTAB_SET_ERROR_AND_EXIT(EINVAL);

    res = f_readdir(dir, &info);
    if (res != FR_OK) DEVOPTAB_SET_ERROR_AND_EXIT(fatdev_translate_error(res));

    if (info.fname[0])
    {
        sprintf(filename, "%s", info.fname);

        fatdev_fill_stat(filestat, &info);
    } else {
        DEVOPTAB_SET_ERROR(ENOENT);
    }

end:
    DEVOPTAB_DEINIT_VARS;
    DEVOPTAB_RETURN_INT(0);
}

static int fatdev_dirclose(struct _reent *r, DIR_ITER *dirState)
{
    FRESULT res = FR_OK;

    FAT_DEV_INIT_DIR_VARS;

    res = f_closedir(dir);
    if (res != FR_OK) DEVOPTAB_SET_ERROR_AND_EXIT(fatdev_translate_error(res));

    memset(dir, 0, sizeof(FFDIR));

end:
    DEVOPTAB_DEINIT_VARS;
    DEVOPTAB_RETURN_INT(0);
}

static int fatdev_statvfs(struct _reent *r, const char *path, struct statvfs *buf)
{
    NX_IGNORE_ARG(path);

    DEVOPTAB_INIT_VARS;
    FAT_DEV_INIT_FS_ACCESS;

    if (!buf) DEVOPTAB_SET_ERROR_AND_EXIT(EINVAL);

    memset(buf, 0, sizeof(struct statvfs));

    buf->f_bsize = FF_MIN_SS;
    buf->f_frsize = FF_MIN_SS;
    buf->f_blocks = ((fs_ctx->n_fatent - 2) * (DWORD)fs_ctx->csize);
    buf->f_bfree = 0;
    buf->f_bavail = 0;
    buf->f_files = 0;
    buf->f_ffree = 0;
    buf->f_favail = 0;
    buf->f_fsid = 0;
    buf->f_flag = (ST_NOSUID | ST_RDONLY);
    buf->f_namemax = FF_LFN_BUF;

end:
    DEVOPTAB_DEINIT_VARS;
    DEVOPTAB_RETURN_INT(0);
}

static const char *fatdev_get_fixed_path(struct _reent *r, const char *path, FATFS *fatfs)
{
    DEVOPTAB_INIT_ERROR_STATE;

    const u8 *p = (const u8*)path;
    ssize_t units = 0;
    u32 code = 0;
    size_t len = 0;
    char name[DEVOPTAB_MOUNT_NAME_LENGTH] = {0};

    if (!r || !path || !*path || !fatfs) DEVOPTAB_SET_ERROR_AND_EXIT(EINVAL);

    snprintf(name, sizeof(name), "%u:", fatfs->pdrv);

    do {
        units = decode_utf8(&code, p);
        if (units < 0) DEVOPTAB_SET_ERROR_AND_EXIT(EILSEQ);
        p += units;
    } while(code >= ' ' && code != ':');

    if (code == ':') path = (const char*)p;

    if (path[0] != '/') DEVOPTAB_SET_ERROR_AND_EXIT(EINVAL);

    p = (const u8*)path;

    do {
        units = decode_utf8(&code, p);
        if (units < 0) DEVOPTAB_SET_ERROR_AND_EXIT(EILSEQ);
        if (code == ':') DEVOPTAB_SET_ERROR_AND_EXIT(EINVAL);
        p += units;
    } while(code >= ' ');

    len = (strlen(name) + strlen(path));
    if (len >= sizeof(g_fatDevicePathBuffer)) DEVOPTAB_SET_ERROR_AND_EXIT(ENAMETOOLONG);

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-truncation"
    snprintf(g_fatDevicePathBuffer, MAX_ELEMENTS(g_fatDevicePathBuffer), "%s%s", name, path);
#pragma GCC diagnostic pop

end:
    DEVOPTAB_RETURN_PTR(g_fatDevicePathBuffer);
}

static void fatdev_fill_stat(struct stat *st, const FILINFO *info)
{
    memset(st, 0, sizeof(struct stat));

    st->st_nlink = 1;

    if (info->fattrib & AM_DIR)
    {
        st->st_mode = (S_IFDIR | S_IRUSR | S_IRGRP | S_IROTH);
    } else {
        st->st_size = (off_t)info->fsize;
        st->st_mode = (S_IFREG | S_IRUSR | S_IRGRP | S_IROTH);
    }

    fatdev_time_fat2posix(info->fdate, info->ftime, &(st->st_mtim.tv_sec));
    fatdev_time_fat2posix(info->crdate, info->crtime, &(st->st_ctim.tv_sec));

    st->st_spare4[0] = (long)info->fattrib;

}

static void fatdev_time_fat2posix(const WORD fat_date, const WORD fat_time, time_t *out_posix_ts)
{
    if (!out_posix_ts) return;

    struct tm timeinfo = {0};

    timeinfo.tm_year = (((fat_date >> 9) & 0x7F) + 80);
    timeinfo.tm_mon = (((fat_date >> 5) & 0xF) - 1);
    timeinfo.tm_mday = (fat_date & 0x1F);
    timeinfo.tm_hour = ((fat_time >> 11) & 0x1F);
    timeinfo.tm_min = ((fat_time >> 5) & 0x3F);
    timeinfo.tm_sec = ((fat_time & 0x1F) << 1);

    *out_posix_ts = mktime(&timeinfo);

}

static int fatdev_translate_error(FRESULT res)
{
    int ret;

    switch(res)
    {
        case FR_OK:
            ret = 0;
            break;
        case FR_DISK_ERR:
        case FR_NOT_READY:
            ret = EIO;
            break;
        case FR_INT_ERR:
        case FR_INVALID_NAME:
        case FR_INVALID_PARAMETER:
            ret = EINVAL;
            break;
        case FR_NO_FILE:
        case FR_NO_PATH:
            ret = ENOENT;
            break;
        case FR_DENIED:
            ret = EACCES;
            break;
        case FR_EXIST:
            ret = EEXIST;
            break;
        case FR_INVALID_OBJECT:
            ret = EFAULT;
            break;
        case FR_WRITE_PROTECTED:
            ret = EROFS;
            break;
        case FR_INVALID_DRIVE:
            ret = ENODEV;
            break;
        case FR_NOT_ENABLED:
            ret = ENOEXEC;
            break;
        case FR_NO_FILESYSTEM:
            ret = ENFILE;
            break;
        case FR_TIMEOUT:
            ret = EAGAIN;
            break;
        case FR_LOCKED:
            ret = EBUSY;
            break;
        case FR_NOT_ENOUGH_CORE:
            ret = ENOMEM;
            break;
        case FR_TOO_MANY_OPEN_FILES:
            ret = EMFILE;
            break;
        default:
            ret = EPERM;
            break;
    }

    return ret;
}
