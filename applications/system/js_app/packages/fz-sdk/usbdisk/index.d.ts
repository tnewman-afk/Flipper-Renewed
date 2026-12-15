/**
 * Module for USB mass storage emulation
 * @version Available with JS feature `usbdisk`
 * @module
 */

/**
 * @brief Create a disk image and format it as FAT
 *
 * The image is grown in one go and then formatted, so it is ready to use as soon
 * as this returns. Fails if something already exists at `path`, and removes a
 * half-made image if it fails part way.
 *
 * @param path Where to create the image
 * @param size Image size in bytes, rounded down to a 512-byte block
 * @version Available with JS feature `usbdisk-createimage`
 */
export declare function createImage(path: string, size: number): void;

/**
 * @brief Start emulating mass storage device
 * @param path The disk image to emulate
 */
export declare function start(path: string): void;

/**
 * @brief Stop emulating mass storage device
 */
export declare function stop(): void;

/**
 * @brief Check if the mass storage device was exected
 * 
 * Useful as a loop condition with a delay, so UsbDisk keeps running until ejected
 * 
 */
export declare function wasEjected(): boolean;
