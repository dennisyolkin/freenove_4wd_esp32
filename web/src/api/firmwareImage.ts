/*
 * What a firmware file (.bin) says about itself. ESP-IDF puts a description of the app near its
 * start (esp_app_desc_t in esp_app_desc.h), so that no upload is needed to find out.
 */

export interface FirmwareImage {
  version: string
  /** Same as SystemInfo.firmware.build_id once this image runs */
  buildId: string
  data: ArrayBuffer
}

/** Name in the top-level CMakeLists.txt. The car refuses other projects' firmware too. */
const PROJECT_NAME = 'freenove_4wd_esp32'

const IMAGE_MAGIC = 0xe9
const DESCRIPTION_MAGIC = 0xabcd5432

/** Byte positions in the file: 32 bytes of image headers, then the fields of esp_app_desc_t. */
const DESCRIPTION_AT = 32
const VERSION_AT = DESCRIPTION_AT + 16
const PROJECT_AT = DESCRIPTION_AT + 48
const ELF_SHA256_AT = DESCRIPTION_AT + 144
const HEADER_LENGTH = DESCRIPTION_AT + 256

const TEXT_LENGTH = 32
const BUILD_ID_BYTES = 4

/** A text of up to 32 bytes; shorter ones are filled up with zeros. */
function readText(header: ArrayBuffer, at: number): string {
  const text = new TextDecoder().decode(new Uint8Array(header, at, TEXT_LENGTH))
  return text.split('\0')[0]
}

function readHex(header: ArrayBuffer, at: number, length: number): string {
  const bytes = [...new Uint8Array(header, at, length)]
  return bytes.map((byte) => byte.toString(16).padStart(2, '0')).join('')
}

/** Throws an Error with a message for the user if the file isn't firmware for this car. */
export async function readFirmwareImage(file: File): Promise<FirmwareImage> {
  // Only the start at first: someone may pick a huge file by mistake.
  const header = await file.slice(0, HEADER_LENGTH).arrayBuffer()
  const view = new DataView(header)
  if (
    header.byteLength < HEADER_LENGTH ||
    view.getUint8(0) !== IMAGE_MAGIC ||
    view.getUint32(DESCRIPTION_AT, true) !== DESCRIPTION_MAGIC // true: lowest byte first
  ) {
    throw new Error(`${file.name} is not a firmware file.`)
  }
  const project = readText(header, PROJECT_AT)
  if (project !== PROJECT_NAME) {
    throw new Error(`${file.name} is firmware of another project (${project}).`)
  }
  return {
    version: readText(header, VERSION_AT),
    buildId: readHex(header, ELF_SHA256_AT, BUILD_ID_BYTES),
    // In memory from here on, so a new build in the meantime can't change it.
    data: await file.arrayBuffer(),
  }
}
