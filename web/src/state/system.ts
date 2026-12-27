import { api } from '../api/client'
import { createResource } from './resource'

/** Shared by the Hardware and Firmware cards. */
export const systemInfo = createResource(api.getSystem)

export const i2cScan = createResource(api.getI2cScan)

export const crashInfo = createResource(api.getCrash)
