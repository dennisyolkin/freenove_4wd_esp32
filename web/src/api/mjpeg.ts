/*
 * Splits an MJPEG response into its pictures. The body looks like this, repeated without end
 * (see main/api/api_camera_stream.c):
 *
 *   \r\n--frame\r\nContent-Type: image/jpeg\r\nContent-Length: 19234\r\n\r\n<JPEG bytes>
 *
 * An <img> can play this by itself, but it keeps showing the last picture when the stream ends
 * or stalls, and the page can't tell. Here every picture is an event we can act on.
 */

const HEADER_END = [13, 10, 13, 10] // \r\n\r\n

/** Yields one JPEG after another; returns when the car ends the stream. */
export async function* readMjpeg(body: ReadableStream<Uint8Array>): AsyncGenerator<Blob> {
  const reader = body.getReader()
  let buffer = new Uint8Array(0)
  try {
    for (;;) {
      // Network chunks don't line up with pictures: collect until one is complete.
      const { done, value } = await reader.read()
      if (done) return
      buffer = concat(buffer, value)
      for (let part = takePicture(buffer); part; part = takePicture(buffer)) {
        buffer = part.rest
        yield part.picture
      }
    }
  } finally {
    // Also runs when the caller leaves its loop early: closes the connection.
    reader.cancel().catch(() => {})
  }
}

/** The first picture in the buffer and what follows it, or null if it isn't complete yet. */
function takePicture(
  buffer: Uint8Array<ArrayBuffer>,
): { picture: Blob; rest: Uint8Array<ArrayBuffer> } | null {
  const headerEnd = indexOfHeaderEnd(buffer)
  if (headerEnd < 0) return null
  const header = new TextDecoder().decode(buffer.subarray(0, headerEnd))
  const length = /content-length: *(\d+)/i.exec(header)?.[1]
  if (length === undefined) throw new Error('unexpected data in the camera stream')

  const start = headerEnd + HEADER_END.length
  const end = start + Number(length)
  if (buffer.length < end) return null
  return {
    picture: new Blob([buffer.subarray(start, end)], { type: 'image/jpeg' }),
    rest: buffer.slice(end),
  }
}

function indexOfHeaderEnd(buffer: Uint8Array): number {
  for (let i = 0; i + HEADER_END.length <= buffer.length; i++) {
    if (HEADER_END.every((byte, k) => buffer[i + k] === byte)) return i
  }
  return -1
}

function concat(a: Uint8Array, b: Uint8Array): Uint8Array<ArrayBuffer> {
  const joined = new Uint8Array(a.length + b.length)
  joined.set(a)
  joined.set(b, a.length)
  return joined
}
