/*
 * hfs_dev.c
 *
 * Loosely based on fs_dev.c from libnx, et al.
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

#define HFS_DEV_INIT_FILE_VARS  DEVOPTAB_INIT_FILE_VARS(HashFileSystemFileState)
#define HFS_DEV_INIT_DIR_VARS   DEVOPTAB_INIT_DIR_VARS(HashFileSystemDirectoryState)
#define HFS_DEV_INIT_FS_ACCESS  DEVOPTAB_DECL_FS_CTX(HashFileSystemContext)

typedef struct {
    u32 index;
    const HashFileSystemEntry *hfs_entry;
    const char *name;
    u64 offset;
} HashFileSystemFileState;

typedef struct {
    u8 state;
    u32 index;
} HashFileSystemDirectoryState;

static int       hfsdev_open(struct _reent *r, void *fd, const char *path, int flags, int mode);
static int       hfsdev_close(struct _reent *r, void *fd);
static ssize_t   hfsdev_read(struct _reent *r, void *fd, char *ptr, size_t len);
static off_t     hfsdev_seek(struct _reent *r, void *fd, off_t pos, int dir);
static int       hfsdev_fstat(struct _reent *r, void *fd, struct stat *st);
static int       hfsdev_stat(struct _reent *r, const char *file, struct stat *st);
static DIR_ITER* hfsdev_diropen(struct _reent *r, DIR_ITER *dirState, const char *path);
static int       hfsdev_dirreset(struct _reent *r, DIR_ITER *dirState);
static int       hfsdev_dirnext(struct _reent *r, DIR_ITER *dirState, char *filename, struct stat *filestat);
static int       hfsdev_dirclose(struct _reent *r, DIR_ITER *dirState);
static int       hfsdev_statvfs(struct _reent *r, const char *path, struct statvfs *buf);

static const char *hfsdev_get_truncated_path(struct _reent *r, const char *path);

static void hfsdev_fill_stat(struct stat *st, u32 index, const HashFileSystemEntry *hfs_entry, time_t mount_time);

static const devoptab_t hfsdev_devoptab = {
    .name         = NULL,
    .structSize   = sizeof(HashFileSystemFileState),
    .open_r       = hfsdev_open,
    .close_r      = hfsdev_close,
    .write_r      = rodev_write,
    .read_r       = hfsdev_read,
    .seek_r       = hfsdev_seek,
    .fstat_r      = hfsdev_fstat,
    .stat_r       = hfsdev_stat,
    .link_r       = rodev_link,
    .unlink_r     = rodev_unlink,
    .chdir_r      = rodev_chdir,
    .rename_r     = rodev_rename,
    .mkdir_r      = rodev_mkdir,
    .dirStateSize = sizeof(HashFileSystemDirectoryState),
    .diropen_r    = hfsdev_diropen,
    .dirreset_r   = hfsdev_dirreset,
    .dirnext_r    = hfsdev_dirnext,
    .dirclose_r   = hfsdev_dirclose,
    .statvfs_r    = hfsdev_statvfs,
    .ftruncate_r  = rodev_ftruncate,
    .fsync_r      = rodev_fsync,
    .deviceData   = NULL,
    .chmod_r      = rodev_chmod,
    .fchmod_r     = rodev_fchmod,
    .rmdir_r      = rodev_rmdir,
    .lstat_r      = hfsdev_stat,
    .utimes_r     = rodev_utimes,
    .fpathconf_r  = rodev_fpathconf,
    .pathconf_r   = rodev_pathconf,
    .symlink_r    = rodev_symlink,
    .readlink_r   = rodev_readlink
};

const devoptab_t *hfsdev_get_devoptab()
{
    return &hfsdev_devoptab;
}

static int hfsdev_open(struct _reent *r, void *fd, const char *path, int flags, int mode)
{
    NX_IGNORE_ARG(mode);

    HFS_DEV_INIT_FILE_VARS;
    HFS_DEV_INIT_FS_ACCESS;

    if ((flags & (O_WRONLY | O_RDWR | O_APPEND | O_CREAT | O_TRUNC | O_EXCL))) DEVOPTAB_SET_ERROR_AND_EXIT(EROFS);

    if (!(path = hfsdev_get_truncated_path(r, path))) DEVOPTAB_EXIT;

    memset(file, 0, sizeof(HashFileSystemFileState));

    if (!hfsGetEntryIndexByName(fs_ctx, path, &(file->index)) || !(file->hfs_entry = hfsGetEntryByIndex(fs_ctx, file->index)) || \
        !(file->name = hfsGetEntryNameByIndex(fs_ctx, file->index))) DEVOPTAB_SET_ERROR(ENOENT);

end:
    DEVOPTAB_DEINIT_VARS;
    DEVOPTAB_RETURN_INT(0);
}

static int hfsdev_close(struct _reent *r, void *fd)
{
    HFS_DEV_INIT_FILE_VARS;

    memset(file, 0, sizeof(HashFileSystemFileState));

end:
    DEVOPTAB_DEINIT_VARS;
    DEVOPTAB_RETURN_INT(0);
}

static ssize_t hfsdev_read(struct _reent *r, void *fd, char *ptr, size_t len)
{
    HFS_DEV_INIT_FILE_VARS;
    HFS_DEV_INIT_FS_ACCESS;

    if (!ptr || !len) DEVOPTAB_SET_ERROR_AND_EXIT(EINVAL);

    if (!hfsReadEntryData(fs_ctx, file->hfs_entry, ptr, len, file->offset)) DEVOPTAB_SET_ERROR_AND_EXIT(EIO);

    file->offset += len;

end:
    DEVOPTAB_DEINIT_VARS;
    DEVOPTAB_RETURN_INT((ssize_t)len);
}

static off_t hfsdev_seek(struct _reent *r, void *fd, off_t pos, int dir)
{
    off_t offset = 0;

    HFS_DEV_INIT_FILE_VARS;

    switch(dir)
    {
        case SEEK_SET:
            break;
        case SEEK_CUR:
            offset = (off_t)file->offset;
            break;
        case SEEK_END:
            offset = (off_t)file->hfs_entry->size;
            break;
        default:
            DEVOPTAB_SET_ERROR_AND_EXIT(EINVAL);
    }

    if (pos < 0 && offset < -pos) DEVOPTAB_SET_ERROR_AND_EXIT(EINVAL);

    offset += pos;

    if (offset > (off_t)file->hfs_entry->size) DEVOPTAB_SET_ERROR_AND_EXIT(EOVERFLOW);

    file->offset = (u64)offset;

end:
    DEVOPTAB_DEINIT_VARS;
    DEVOPTAB_RETURN_INT(offset);
}

static int hfsdev_fstat(struct _reent *r, void *fd, struct stat *st)
{
    HFS_DEV_INIT_FILE_VARS;

    if (!st) DEVOPTAB_SET_ERROR_AND_EXIT(EINVAL);

    hfsdev_fill_stat(st, file->index, file->hfs_entry, dev_ctx->mount_time);

end:
    DEVOPTAB_DEINIT_VARS;
    DEVOPTAB_RETURN_INT(0);
}

static int hfsdev_stat(struct _reent *r, const char *file, struct stat *st)
{
    u32 index = 0;
    const HashFileSystemEntry *hfs_entry = NULL;

    DEVOPTAB_INIT_VARS;
    HFS_DEV_INIT_FS_ACCESS;

    if (!st) DEVOPTAB_SET_ERROR_AND_EXIT(EINVAL);

    if (!(file = hfsdev_get_truncated_path(r, file))) DEVOPTAB_EXIT;

    if (!hfsGetEntryIndexByName(fs_ctx, file, &index) || !(hfs_entry = hfsGetEntryByIndex(fs_ctx, index))) DEVOPTAB_SET_ERROR_AND_EXIT(ENOENT);

    hfsdev_fill_stat(st, index, hfs_entry, dev_ctx->mount_time);

end:
    DEVOPTAB_DEINIT_VARS;
    DEVOPTAB_RETURN_INT(0);
}

static DIR_ITER *hfsdev_diropen(struct _reent *r, DIR_ITER *dirState, const char *path)
{
    DIR_ITER *ret = NULL;

    HFS_DEV_INIT_DIR_VARS;

    if (!(path = hfsdev_get_truncated_path(r, path))) DEVOPTAB_EXIT;
    if (*path) DEVOPTAB_SET_ERROR_AND_EXIT(ENOENT);

    memset(dir, 0, sizeof(HashFileSystemDirectoryState));

    ret = dirState;

end:
    DEVOPTAB_DEINIT_VARS;
    DEVOPTAB_RETURN_PTR(ret);
}

static int hfsdev_dirreset(struct _reent *r, DIR_ITER *dirState)
{
    HFS_DEV_INIT_DIR_VARS;

    dir->state = 0;
    dir->index = 0;

end:
    DEVOPTAB_DEINIT_VARS;
    DEVOPTAB_RETURN_INT(0);
}

static int hfsdev_dirnext(struct _reent *r, DIR_ITER *dirState, char *filename, struct stat *filestat)
{
    const HashFileSystemEntry *hfs_entry = NULL;
    const char *fname = NULL;

    HFS_DEV_INIT_DIR_VARS;
    HFS_DEV_INIT_FS_ACCESS;

    if (!filename || !filestat) DEVOPTAB_SET_ERROR_AND_EXIT(EINVAL);

    if (dir->state < 2)
    {
        memset(filestat, 0, sizeof(struct stat));

        filestat->st_nlink = (2 + hfsGetEntryCount(fs_ctx));
        filestat->st_mode = (S_IFDIR | S_IRUSR | S_IRGRP | S_IROTH);
        filestat->st_atime = filestat->st_mtime = filestat->st_ctime = dev_ctx->mount_time;

        sprintf(filename, "%s", dir->state == 0 ? "." : "..");

        dir->state++;

        DEVOPTAB_EXIT;
    }

    if (dir->index >= hfsGetEntryCount(fs_ctx)) DEVOPTAB_SET_ERROR_AND_EXIT(ENOENT);

    if (!(hfs_entry = hfsGetEntryByIndex(fs_ctx, dir->index)) || !(fname = hfsGetEntryName(fs_ctx, hfs_entry))) DEVOPTAB_SET_ERROR_AND_EXIT(EIO);
    if (strlen(fname) > NAME_MAX) DEVOPTAB_SET_ERROR_AND_EXIT(ENAMETOOLONG);

    sprintf(filename, "%s", fname);

    hfsdev_fill_stat(filestat, dir->index, hfs_entry, dev_ctx->mount_time);

    dir->index++;

end:
    DEVOPTAB_DEINIT_VARS;
    DEVOPTAB_RETURN_INT(0);
}

static int hfsdev_dirclose(struct _reent *r, DIR_ITER *dirState)
{
    HFS_DEV_INIT_DIR_VARS;

    memset(dir, 0, sizeof(HashFileSystemDirectoryState));

end:
    DEVOPTAB_DEINIT_VARS;
    DEVOPTAB_RETURN_INT(0);
}

static int hfsdev_statvfs(struct _reent *r, const char *path, struct statvfs *buf)
{
    NX_IGNORE_ARG(path);

    u64 ext_fs_size = 0;

    DEVOPTAB_INIT_VARS;
    HFS_DEV_INIT_FS_ACCESS;

    if (!buf) DEVOPTAB_SET_ERROR_AND_EXIT(EINVAL);

    if (!hfsGetTotalDataSize(fs_ctx, &ext_fs_size)) DEVOPTAB_SET_ERROR_AND_EXIT(EIO);

    memset(buf, 0, sizeof(struct statvfs));

    buf->f_bsize = 1;
    buf->f_frsize = 1;
    buf->f_blocks = ext_fs_size;
    buf->f_bfree = 0;
    buf->f_bavail = 0;
    buf->f_files = 0;
    buf->f_ffree = 0;
    buf->f_favail = 0;
    buf->f_fsid = 0;
    buf->f_flag = (ST_NOSUID | ST_RDONLY);
    buf->f_namemax = FS_MAX_PATH;

end:
    DEVOPTAB_DEINIT_VARS;
    DEVOPTAB_RETURN_INT(0);
}

static const char *hfsdev_get_truncated_path(struct _reent *r, const char *path)
{
    DEVOPTAB_INIT_ERROR_STATE;

    const u8 *p = (const u8*)path;
    ssize_t units = 0;
    u32 code = 0;
    size_t len = 0;
    bool path_sep_skipped = false;

    if (!r || !path || !*path) DEVOPTAB_SET_ERROR_AND_EXIT(EINVAL);

    do {
        units = decode_utf8(&code, p);
        if (units < 0) DEVOPTAB_SET_ERROR_AND_EXIT(EILSEQ);
        p += units;
    } while(code >= ' ' && code != ':');

    if (code == ':') path = (const char*)p;

    if (path[0] == '/')
    {
        path++;
        path_sep_skipped = true;
    }

    p = (const u8*)path;

    do {
        units = decode_utf8(&code, p);
        if (units < 0) DEVOPTAB_SET_ERROR_AND_EXIT(EILSEQ);
        if (code == ':' || code == '/') DEVOPTAB_SET_ERROR_AND_EXIT(EINVAL);
        p += units;
    } while(code >= ' ');

    len = strlen(path);
    if (!len && !path_sep_skipped) DEVOPTAB_SET_ERROR_AND_EXIT(EINVAL);
    if (len >= FS_MAX_PATH) DEVOPTAB_SET_ERROR_AND_EXIT(ENAMETOOLONG);

end:
    DEVOPTAB_RETURN_PTR(path);
}

static void hfsdev_fill_stat(struct stat *st, u32 index, const HashFileSystemEntry *hfs_entry, time_t mount_time)
{
    memset(st, 0, sizeof(struct stat));

    st->st_ino = index;
    st->st_mode = (S_IFREG | S_IRUSR | S_IRGRP | S_IROTH);
    st->st_nlink = 1;
    st->st_size = (off_t)hfs_entry->size;
    st->st_atime = st->st_mtime = st->st_ctime = mount_time;
}
