#include <core/nxdt_utils.h>
#include <core/bis_storage.h>

#include <core/devoptab/fatfs/ff.h>
#include <core/devoptab/fatfs/diskio.h>

DSTATUS disk_status (
    BYTE pdrv
)
{
    NX_IGNORE_ARG(pdrv);
    return 0;
}

DSTATUS disk_initialize (
    BYTE pdrv
)
{
    NX_IGNORE_ARG(pdrv);
    return 0;
}

DRESULT disk_read (
    BYTE pdrv,
    BYTE *buff,
    LBA_t sector,
    UINT count
)
{
    FsStorage *bis_storage = NULL;
    u64 offset = 0, size = 0;
    Result rc = 0;
    DRESULT ret = RES_PARERR;

    bisStorageControlMutex(true);

    bis_storage = bisStorageGetFsStorageByFatFsDriveNumber(pdrv);
    if (!bis_storage)
    {
        LOG_MSG_ERROR("Failed to retrieve FsStorage object for drive number %u!", pdrv);
        goto end;
    }

    offset = ((u64)FF_MAX_SS * (u64)sector);
    size = ((u64)FF_MAX_SS * (u64)count);

    rc = fsStorageRead(bis_storage, (s64)offset, buff, size);
    ret = (R_SUCCEEDED(rc) ? RES_OK : RES_ERROR);
    if (ret == RES_ERROR) LOG_MSG_ERROR("Failed to read 0x%lX-byte long block at offset 0x%lX from drive number %u!", offset, size, pdrv);

end:
    bisStorageControlMutex(false);

    return ret;
}

#if FF_FS_READONLY == 0

DRESULT disk_write (
    BYTE pdrv,
    const BYTE *buff,
    LBA_t sector,
    UINT count
)
{
    NX_IGNORE_ARG(pdrv);
    NX_IGNORE_ARG(buff);
    NX_IGNORE_ARG(sector);
    NX_IGNORE_ARG(count);
    return RES_OK;
}

#endif

DRESULT disk_ioctl (
    BYTE pdrv,
    BYTE cmd,
    void *buff
)
{
    NX_IGNORE_ARG(pdrv);
    NX_IGNORE_ARG(cmd);
    NX_IGNORE_ARG(buff);
    return RES_OK;
}
