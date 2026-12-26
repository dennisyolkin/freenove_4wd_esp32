import type { DriveAnswer, DriveCommand } from './types'

/*
 * The WebSocket to /api/drive: one connection that stays open. Unlike separate requests, its
 * messages arrive in the order they were sent, so a stop can never be overtaken by an older "run".
 */

export interface DriveSocket {
  /** Send a command, or `{}` to only check the connection. The car answers every message, in order. */
  send(command: DriveCommand | Record<string, never>): void
  close(): void
}

export interface DriveSocketEvents {
  onOpen(): void
  onAnswer(answer: DriveAnswer): void
  /** Another page drives now; the car ignores this connection. */
  onTakenOver(): void
  /** The connection broke. Not called after close(). */
  onClose(): void
}

export function openDriveSocket(events: DriveSocketEvents): DriveSocket {
  const socket = new WebSocket(`ws://${location.host}/api/drive`)
  socket.onopen = () => events.onOpen()
  socket.onmessage = ({ data }) => {
    const message = JSON.parse(data as string) as DriveAnswer | { taken_over: true }
    if ('taken_over' in message) events.onTakenOver()
    else events.onAnswer(message)
  }
  socket.onclose = () => events.onClose()
  return {
    send: (command) => socket.send(JSON.stringify(command)),
    close() {
      socket.onopen = socket.onmessage = socket.onclose = null
      socket.close()
    },
  }
}
