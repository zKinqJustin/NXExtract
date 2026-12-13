/*
 * nxdt_romfs_dev.c
 *
 * Loosely based on romfs_dev.c from libnx, et al.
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

#define ROMFS_DEV_INIT_FILE_VARS    DEVOPTAB_INIT_FILE_VARS(RomFileSystemFileState)
#define ROMFS_DEV_INIT_DIR_VARS     DEVOPTAB_INIT_DIR_VARS(RomFileSystemDirectoryState)
#define ROMFS_DEV_INIT_FS_ACCESS    DEVOPTAB_DECL_FS_CTX(RomFileSystemContext)

#define ROMFS_FILE_INODE(file)      ((u64)(file - fs_ctx->file_table) + (fs_ctx->dir_table_size / 4))
#define ROMFS_DIR_INODE(dir)        (u64)(dir - fs_ctx->dir_table)

typedef struct {
    const RomFileSystemFileEntry *file_entry;
    u64 data_offset;
} RomFileSystemFileState;

typedef struct {
    const RomFileSystemDirectoryEntry *dir_entry;
    u8 state;
    u64 cur_dir_offset;
    u64 cur_file_offset;
} RomFileSystemDirectoryState;

static int       romfsdev_open(struct _reent *r, void *fd, const char *path, int flags, int mode);
static int       romfsdev_close(struct _reent *r, void *fd);
static ssize_t   romfsdev_read(struct _reent *r, void *fd, char *ptr, size_t len);
static off_t     romfsdev_seek(struct _reent *r, void *fd, off_t pos, int dir);
static int       romfsdev_fstat(struct _reent *r, void *fd, struct stat *st);
static int       romfsdev_stat(struct _reent *r, const char *file, struct stat *st);
static DIR_ITER* romfsdev_diropen(struct _reent *r, DIR_ITER *dirState, const char *path);
static int       romfsdev_dirreset(struct _reent *r, DIR_ITER *dirState);
static int       romfsdev_dirnext(struct _reent *r, DIR_ITER *dirState, char *filename, struct stat *filestat);
static int       romfsdev_dirclose(struct _reent *r, DIR_ITER *dirState);
static int       romfsdev_statvfs(struct _reent *r, const char *path, struct statvfs *buf);

static const char *romfsdev_get_truncated_path(struct _reent *r, const char *path);

static void romfsdev_fill_file_stat(struct stat *st, const RomFileSystemContext *fs_ctx, const RomFileSystemFileEntry *file_entry, time_t mount_time);
static void romfsdev_fill_dir_stat(struct stat *st, const RomFileSystemContext *fs_ctx, const RomFileSystemDirectoryEntry *dir_entry, time_t mount_time);

static nlink_t romfsdev_get_dir_nlink(const RomFileSystemContext *ctx, const RomFileSystemDirectoryEntry *dir_entry);

static const devoptab_t romfsdev_devoptab = {
    .name         = NULL,
    .structSize   = sizeof(RomFileSystemFileState),
    .open_r       = romfsdev_open,
    .close_r      = romfsdev_close,
    .write_r      = rodev_write,
    .read_r       = romfsdev_read,
    .seek_r       = romfsdev_seek,
    .fstat_r      = romfsdev_fstat,
    .stat_r       = romfsdev_stat,
    .link_r       = rodev_link,
    .unlink_r     = rodev_unlink,
    .chdir_r      = rodev_chdir,
    .rename_r     = rodev_rename,
    .mkdir_r      = rodev_mkdir,
    .dirStateSize = sizeof(RomFileSystemDirectoryState),
    .diropen_r    = romfsdev_diropen,
    .dirreset_r   = romfsdev_dirreset,
    .dirnext_r    = romfsdev_dirnext,
    .dirclose_r   = romfsdev_dirclose,
    .statvfs_r    = romfsdev_statvfs,
    .ftruncate_r  = rodev_ftruncate,
    .fsync_r      = rodev_fsync,
    .deviceData   = NULL,
    .chmod_r      = rodev_chmod,
    .fchmod_r     = rodev_fchmod,
    .rmdir_r      = rodev_rmdir,
    .lstat_r      = romfsdev_stat,
    .utimes_r     = rodev_utimes,
    .fpathconf_r  = rodev_fpathconf,
    .pathconf_r   = rodev_pathconf,
    .symlink_r    = rodev_symlink,
    .readlink_r   = rodev_readlink
};

const devoptab_t *romfsdev_get_devoptab()
{
    return &romfsdev_devoptab;
}

static int romfsdev_open(struct _reent *r, void *fd, const char *path, int flags, int mode)
{
    NX_IGNORE_ARG(mode);

    ROMFS_DEV_INIT_FILE_VARS;
    ROMFS_DEV_INIT_FS_ACCESS;

    if ((flags & (O_WRONLY | O_RDWR | O_APPEND | O_CREAT | O_TRUNC | O_EXCL))) DEVOPTAB_SET_ERROR_AND_EXIT(EROFS);

    if (!(path = romfsdev_get_truncated_path(r, path))) DEVOPTAB_EXIT;

    memset(file, 0, sizeof(RomFileSystemFileState));

    if (!(file->file_entry = romfsGetFileEntryByPath(fs_ctx, path))) DEVOPTAB_SET_ERROR(ENOENT);

end:
    DEVOPTAB_DEINIT_VARS;
    DEVOPTAB_RETURN_INT(0);
}

static int romfsdev_close(struct _reent *r, void *fd)
{
    ROMFS_DEV_INIT_FILE_VARS;

    memset(file, 0, sizeof(RomFileSystemFileState));

end:
    DEVOPTAB_DEINIT_VARS;
    DEVOPTAB_RETURN_INT(0);
}

static ssize_t romfsdev_read(struct _reent *r, void *fd, char *ptr, size_t len)
{
    ROMFS_DEV_INIT_FILE_VARS;
    ROMFS_DEV_INIT_FS_ACCESS;

    if (!ptr || !len) DEVOPTAB_SET_ERROR_AND_EXIT(EINVAL);

    if (!romfsReadFileEntryData(fs_ctx, file->file_entry, ptr, len, file->data_offset)) DEVOPTAB_SET_ERROR_AND_EXIT(EIO);

    file->data_offset += len;

end:
    DEVOPTAB_DEINIT_VARS;
    DEVOPTAB_RETURN_INT((ssize_t)len);
}

static off_t romfsdev_seek(struct _reent *r, void *fd, off_t pos, int dir)
{
    off_t offset = 0;

    ROMFS_DEV_INIT_FILE_VARS;

    switch(dir)
    {
        case SEEK_SET:
            break;
        case SEEK_CUR:
            offset = (off_t)file->data_offset;
            break;
        case SEEK_END:
            offset = (off_t)file->file_entry->size;
            break;
        default:
            DEVOPTAB_SET_ERROR_AND_EXIT(EINVAL);
    }

    if (pos < 0 && offset < -pos) DEVOPTAB_SET_ERROR_AND_EXIT(EINVAL);

    offset += pos;

    if (offset > (off_t)file->file_entry->size) DEVOPTAB_SET_ERROR_AND_EXIT(EOVERFLOW);

    file->data_offset = (u64)offset;

end:
    DEVOPTAB_DEINIT_VARS;
    DEVOPTAB_RETURN_INT(offset);
}

static int romfsdev_fstat(struct _reent *r, void *fd, struct stat *st)
{
    ROMFS_DEV_INIT_FILE_VARS;
    ROMFS_DEV_INIT_FS_ACCESS;

    if (!st) DEVOPTAB_SET_ERROR_AND_EXIT(EINVAL);

    romfsdev_fill_file_stat(st, fs_ctx, file->file_entry, dev_ctx->mount_time);

end:
    DEVOPTAB_DEINIT_VARS;
    DEVOPTAB_RETURN_INT(0);
}

static int romfsdev_stat(struct _reent *r, const char *file, struct stat *st)
{
    const RomFileSystemDirectoryEntry *dir_entry = NULL;
    const RomFileSystemFileEntry *file_entry = NULL;

    DEVOPTAB_INIT_VARS;
    ROMFS_DEV_INIT_FS_ACCESS;

    if (!st) DEVOPTAB_SET_ERROR_AND_EXIT(EINVAL);

    if (!(file = romfsdev_get_truncated_path(r, file))) DEVOPTAB_EXIT;

    if ((dir_entry = romfsGetDirectoryEntryByPath(fs_ctx, file)))
    {
        romfsdev_fill_dir_stat(st, fs_ctx, dir_entry, dev_ctx->mount_time);
    } else
    if ((file_entry = romfsGetFileEntryByPath(fs_ctx, file)))
    {
        romfsdev_fill_file_stat(st, fs_ctx, file_entry, dev_ctx->mount_time);
    }

    if (!dir_entry && !file_entry) DEVOPTAB_SET_ERROR(ENOENT);

end:
    DEVOPTAB_DEINIT_VARS;
    DEVOPTAB_RETURN_INT(0);
}

static DIR_ITER *romfsdev_diropen(struct _reent *r, DIR_ITER *dirState, const char *path)
{
    DIR_ITER *ret = NULL;

    ROMFS_DEV_INIT_DIR_VARS;
    ROMFS_DEV_INIT_FS_ACCESS;

    if (!(path = romfsdev_get_truncated_path(r, path))) DEVOPTAB_EXIT;

    memset(dir, 0, sizeof(RomFileSystemDirectoryState));

    if (!(dir->dir_entry = romfsGetDirectoryEntryByPath(fs_ctx, path))) DEVOPTAB_SET_ERROR_AND_EXIT(ENOENT);

    dir->cur_dir_offset = dir->dir_entry->directory_offset;
    dir->cur_file_offset = dir->dir_entry->file_offset;

    ret = dirState;

end:
    DEVOPTAB_DEINIT_VARS;
    DEVOPTAB_RETURN_PTR(ret);
}

static int romfsdev_dirreset(struct _reent *r, DIR_ITER *dirState)
{
    ROMFS_DEV_INIT_DIR_VARS;

    dir->state = 0;
    dir->cur_dir_offset = dir->dir_entry->directory_offset;
    dir->cur_file_offset = dir->dir_entry->file_offset;

end:
    DEVOPTAB_DEINIT_VARS;
    DEVOPTAB_RETURN_INT(0);
}

static int romfsdev_dirnext(struct _reent *r, DIR_ITER *dirState, char *filename, struct stat *filestat)
{
    ROMFS_DEV_INIT_DIR_VARS;
    ROMFS_DEV_INIT_FS_ACCESS;

    if (!filename || !filestat) DEVOPTAB_SET_ERROR_AND_EXIT(EINVAL);

    if (dir->state < 2)
    {
        const RomFileSystemDirectoryEntry *dir_entry = (dir->state == 0 ? dir->dir_entry : romfsGetDirectoryEntryByOffset(fs_ctx, dir->dir_entry->parent_offset));
        if (!dir_entry) DEVOPTAB_SET_ERROR_AND_EXIT(EFAULT);

        romfsdev_fill_dir_stat(filestat, fs_ctx, dir_entry, dev_ctx->mount_time);
        sprintf(filename, "%s", dir->state == 0 ? "." : "..");

        dir->state++;

        DEVOPTAB_EXIT;
    }

    if (dir->cur_dir_offset != ROMFS_VOID_ENTRY)
    {
        const RomFileSystemDirectoryEntry *dir_entry = romfsGetDirectoryEntryByOffset(fs_ctx, dir->cur_dir_offset);
        if (!dir_entry) DEVOPTAB_SET_ERROR_AND_EXIT(EFAULT);
        if (dir_entry->name_length > NAME_MAX) DEVOPTAB_SET_ERROR_AND_EXIT(ENAMETOOLONG);

        romfsdev_fill_dir_stat(filestat, fs_ctx, dir_entry, dev_ctx->mount_time);
        snprintf(filename, NAME_MAX + 1, "%.*s", (int)dir_entry->name_length, dir_entry->name);

        dir->cur_dir_offset = dir_entry->next_offset;

        DEVOPTAB_EXIT;
    }

    if (dir->cur_file_offset != ROMFS_VOID_ENTRY)
    {
        const RomFileSystemFileEntry *file_entry = romfsGetFileEntryByOffset(fs_ctx, dir->cur_file_offset);
        if (!file_entry) DEVOPTAB_SET_ERROR_AND_EXIT(EFAULT);
        if (file_entry->name_length > NAME_MAX) DEVOPTAB_SET_ERROR_AND_EXIT(ENAMETOOLONG);

        romfsdev_fill_file_stat(filestat, fs_ctx, file_entry, dev_ctx->mount_time);
        snprintf(filename, NAME_MAX + 1, "%.*s", (int)file_entry->name_length, file_entry->name);

        dir->cur_file_offset = file_entry->next_offset;

        DEVOPTAB_EXIT;
    }

    DEVOPTAB_SET_ERROR(ENOENT);

end:
    DEVOPTAB_DEINIT_VARS;
    DEVOPTAB_RETURN_INT(0);
}

static int romfsdev_dirclose(struct _reent *r, DIR_ITER *dirState)
{
    ROMFS_DEV_INIT_DIR_VARS;

    memset(dir, 0, sizeof(RomFileSystemDirectoryState));

end:
    DEVOPTAB_DEINIT_VARS;
    DEVOPTAB_RETURN_INT(0);
}

static int romfsdev_statvfs(struct _reent *r, const char *path, struct statvfs *buf)
{
    NX_IGNORE_ARG(path);

    u64 ext_fs_size = 0;

    DEVOPTAB_INIT_VARS;
    ROMFS_DEV_INIT_FS_ACCESS;

    if (!buf) DEVOPTAB_SET_ERROR_AND_EXIT(EINVAL);

    if (!romfsGetTotalDataSize(fs_ctx, false, &ext_fs_size)) DEVOPTAB_SET_ERROR_AND_EXIT(EIO);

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

static const char *romfsdev_get_truncated_path(struct _reent *r, const char *path)
{
    DEVOPTAB_INIT_ERROR_STATE;

    const u8 *p = (const u8*)path;
    ssize_t units = 0;
    u32 code = 0;
    size_t len = 0;

    if (!r || !path || !*path) DEVOPTAB_SET_ERROR_AND_EXIT(EINVAL);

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

    len = strlen(path);
    if (len >= FS_MAX_PATH) DEVOPTAB_SET_ERROR_AND_EXIT(ENAMETOOLONG);

end:
    DEVOPTAB_RETURN_PTR(path);
}

static void romfsdev_fill_file_stat(struct stat *st, const RomFileSystemContext *fs_ctx, const RomFileSystemFileEntry *file_entry, time_t mount_time)
{
    memset(st, 0, sizeof(struct stat));

    st->st_ino = ROMFS_FILE_INODE(file_entry);
    st->st_mode = (S_IFREG | S_IRUSR | S_IRGRP | S_IROTH);
    st->st_nlink = 1;
    st->st_size = (off_t)file_entry->size;
    st->st_atime = st->st_mtime = st->st_ctime = mount_time;
}

static void romfsdev_fill_dir_stat(struct stat *st, const RomFileSystemContext *fs_ctx, const RomFileSystemDirectoryEntry *dir_entry, time_t mount_time)
{
    memset(st, 0, sizeof(struct stat));

    st->st_ino = ROMFS_DIR_INODE(dir_entry);
    st->st_mode = (S_IFDIR | S_IRUSR | S_IRGRP | S_IROTH);
    st->st_nlink = romfsdev_get_dir_nlink(fs_ctx, dir_entry);
    st->st_size = ALIGN_UP(sizeof(RomFileSystemDirectoryEntry) + dir_entry->name_length, ROMFS_TABLE_ENTRY_ALIGNMENT);
    st->st_atime = st->st_mtime = st->st_ctime = mount_time;
}

static nlink_t romfsdev_get_dir_nlink(const RomFileSystemContext *fs_ctx, const RomFileSystemDirectoryEntry *dir_entry)
{
    u64 cur_entry_offset = 0;
    nlink_t count = 2;

    if (dir_entry->file_offset == ROMFS_VOID_ENTRY && dir_entry->directory_offset == ROMFS_VOID_ENTRY) return count;

    cur_entry_offset = dir_entry->file_offset;
    while(cur_entry_offset != ROMFS_VOID_ENTRY)
    {
        const RomFileSystemFileEntry *cur_file_entry = romfsGetFileEntryByOffset(fs_ctx, cur_entry_offset);
        if (!cur_file_entry) break;

        count++;

        cur_entry_offset = cur_file_entry->next_offset;
    }

    cur_entry_offset = dir_entry->directory_offset;
    while(cur_entry_offset != ROMFS_VOID_ENTRY)
    {
        const RomFileSystemDirectoryEntry *cur_dir_entry = romfsGetDirectoryEntryByOffset(fs_ctx, cur_entry_offset);
        if (!cur_dir_entry) break;

        count++;

        cur_entry_offset = cur_dir_entry->next_offset;
    }

    return count;
}
