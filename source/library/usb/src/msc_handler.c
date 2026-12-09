// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      msc_handler.c      
//      Purpose :   Handles MSC Devices (e.g. USB Keys)
//                  The interface between FatFS and the USB System.
//      Date :      4th December 2026
//      Author :    Veselin Sladkov, Paul Robson (paul@robsons.org.uk)
//
// *******************************************************************************************
// *******************************************************************************************

#include "usb_module.h"
#include "usb_module_local.h"

//
//      Only one USB key is supported (CFG_TUH_MSC is 1). Whatever its USB device address, it is
//      FatFs physical drive 0, mounted as "0:" - the default drive.
//
#define MSC_DRIVE           "0:"                                                    // FatFs drive used for the USB key
#define MSC_PDRV            (0)                                                     // FatFs physical drive number
#define MSC_IO_TIMEOUT      (5*1000)                                                // Give up on a read/write after this (ms)

static FATFS msc_fatfs_volume;                                                      // File system on the USB key.
static uint8_t msc_dev_addr = 0;                                                    // USB device address of the key, 0 if none.
static volatile bool msc_volume_busy = false;                                       // Set while a read/write is in progress.
static volatile bool msc_io_ok = false;                                             // Result of the last read/write.
static scsi_inquiry_resp_t msc_inquiry_resp;
static bool msc_inquiry_complete = false;                                           // Set while a mounted key is available.

/**
 * @brief      Check to see if the USB key has been detected
 *
 * @return     true if detected.
 */
bool USBIsFileSystemAvailable(void) {
    return msc_inquiry_complete;
}

/**
 * @brief      Handle a new USB key device
 *
 * @param[in]  dev_addr  dev address
 * @param      cb_data   cb data
 *
 * @return     True if file system mounted now.
 */
bool inquiry_complete_cb(uint8_t dev_addr, tuh_msc_complete_data_t const *cb_data) {
    if (cb_data->csw->status != 0) {
        LOG("MSC SCSI inquiry failed");
        return false;
    }
    if (msc_dev_addr != 0) {                                                        // Already have a key.
        LOG("Only one USB key is supported");
        return false;
    }

    msc_cbw_t const* cbw = cb_data->cbw;

    // Print out Vendor ID, Product ID and Rev
    LOG("%.8s %.16s rev %.4s", msc_inquiry_resp.vendor_id, msc_inquiry_resp.product_id, msc_inquiry_resp.product_rev);
    // Get capacity of device and print it.
    uint32_t const block_count = tuh_msc_get_block_count(dev_addr, cbw->lun);
    uint32_t const block_size = tuh_msc_get_block_size(dev_addr, cbw->lun);

    LOG("Disk Size: %" PRIu32 " MB", block_count / ((1024*1024)/block_size));
    LOG("Block Count = %" PRIu32 ", Block Size: %" PRIu32 "", block_count, block_size);

    msc_dev_addr = dev_addr;                                                        // Drive 0 is now this device.
    FRESULT result = f_mount(&msc_fatfs_volume, MSC_DRIVE, 1);
    if (result != FR_OK) {
        LOG("MSC filesystem mount failed");
        msc_dev_addr = 0;
        return false;
    }

    msc_inquiry_complete = true;
    return true;
}

/**
 * @brief      Mount device
 *
 * @param[in]  dev_addr  The dev address
 */
void tuh_msc_mount_cb(uint8_t dev_addr) {
    uint8_t const lun = 0;
    //CONWriteString("MSC mounted, inquiring\r\n");
    tuh_msc_inquiry(dev_addr, lun, &msc_inquiry_resp, inquiry_complete_cb, 0);
}

/**
 * @brief      Unmount device
 *
 * @param[in]  dev_addr  The dev address
 */
void tuh_msc_umount_cb(uint8_t dev_addr) {
    if (dev_addr != msc_dev_addr) return;                                           // Not the mounted key.
    msc_inquiry_complete = false;                                                   // No longer available.
    f_unmount(MSC_DRIVE);
    msc_dev_addr = 0;
    msc_volume_busy = false;                                                        // Anything in progress will never finish.
}


/**
 * @brief      Fatfs interface , wait for disk IO
 *
 * @return     true if the read/write completed successfully.
 */
static bool wait_for_disk_io(void) {
    uint32_t timeOut = COMClock() + MSC_IO_TIMEOUT;
    while (msc_volume_busy && COMClock() < timeOut) {                               // Until done, removed (which clears busy)
        tuh_task();                                                                 // or timed out.
    }
    if (msc_volume_busy) {                                                          // Timed out.
        LOG("USB key read/write timed out");
        msc_volume_busy = false;
        return false;
    }
    return msc_io_ok;
}

/**
 * @brief      Check if disk finished
 *
 * @param[in]  dev_addr  The dev address
 * @param      cb_data   The cb data
 *
 * @return     True if finished
 */
static bool disk_io_complete(uint8_t dev_addr, tuh_msc_complete_data_t const *cb_data) {
    msc_io_ok = (cb_data->csw->status == 0);                                        // Did the SCSI command succeed ?
    msc_volume_busy = false;
    return true;
}

/**
 * @brief      Get Disk status
 *
 * @param[in]  pdrv  The pdrv
 *
 * @return     DSTATUS object
 */
DSTATUS disk_status(BYTE pdrv) {
    if (pdrv != MSC_PDRV || msc_dev_addr == 0) return STA_NODISK;
    return tuh_msc_mounted(msc_dev_addr) ? 0 : STA_NODISK;
}

/**
 * @brief      Initialise a drive
 *
 * @param[in]  pdrv  The pdrv
 *
 * @return     DSTATUS object
 */
DSTATUS disk_initialize(BYTE pdrv) {
    return disk_status(pdrv);
}

/**
 * @brief      Read disk
 *
 * @param[in]  pdrv    The pdrv
 * @param      buff    The buffer
 * @param[in]  sector  The sector
 * @param[in]  count   The count
 *
 * @return     DRESULT object
 */
DRESULT disk_read(BYTE pdrv, BYTE *buff, LBA_t sector, UINT count) {
    uint8_t const lun = 0;
    if (pdrv != MSC_PDRV || msc_dev_addr == 0) return RES_NOTRDY;
    msc_io_ok = false;
    msc_volume_busy = true;
    if (!tuh_msc_read10(msc_dev_addr, lun, buff, sector, (uint16_t)count, disk_io_complete, 0)) {
        msc_volume_busy = false;                                                    // Couldn't start it.
        return RES_ERROR;
    }
    return wait_for_disk_io() ? RES_OK : RES_ERROR;
}

/**
 * @brief      Write to disk
 *
 * @param[in]  pdrv    The pdrv
 * @param[in]  buff    The buffer
 * @param[in]  sector  The sector
 * @param[in]  count   The count
 *
 * @return     DRESULT object
 */
DRESULT disk_write(BYTE pdrv, const BYTE *buff, LBA_t sector, UINT count) {
    uint8_t const lun = 0;
    if (pdrv != MSC_PDRV || msc_dev_addr == 0) return RES_NOTRDY;
    msc_io_ok = false;
    msc_volume_busy = true;
    if (!tuh_msc_write10(msc_dev_addr, lun, buff, sector, (uint16_t)count, disk_io_complete, 0)) {
        msc_volume_busy = false;                                                    // Couldn't start it.
        return RES_ERROR;
    }
    return wait_for_disk_io() ? RES_OK : RES_ERROR;
}

/**
 * @brief      Handle IODRV commands
 *
 * @param[in]  pdrv  The pdrv
 * @param[in]  cmd   The command
 * @param      buff  The buffer
 *
 * @return     The value requested.
 */
DRESULT disk_ioctl(BYTE pdrv, BYTE cmd, void *buff) {
    uint8_t const lun = 0;
    if (pdrv != MSC_PDRV || msc_dev_addr == 0) return RES_NOTRDY;
    switch (cmd) {
        case CTRL_SYNC:
            return RES_OK;
        case GET_SECTOR_COUNT:
            *((DWORD *)buff) = (DWORD)tuh_msc_get_block_count(msc_dev_addr, lun);
            return RES_OK;
        case GET_SECTOR_SIZE:
            *((WORD *)buff) = (WORD)tuh_msc_get_block_size(msc_dev_addr, lun);
            return RES_OK;
        case GET_BLOCK_SIZE:
            *((DWORD *)buff) = 1;  // 1 sector
            return RES_OK;
        default:
            return RES_PARERR;
    }
}
