/* Copyright 2013-2019 Homegear GmbH
 *
 * Homegear is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Homegear is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Homegear.  If not, see <http://www.gnu.org/licenses/>.
 *
 * In addition, as a special exception, the copyright holders give
 * permission to link the code of portions of this program with the
 * OpenSSL library under certain conditions as described in each
 * individual source file, and distribute linked combinations
 * including the two.
 * You must obey the GNU General Public License in all respects
 * for all of the code used other than OpenSSL.  If you modify
 * file(s) with this exception, you may extend this exception to your
 * version of the file(s), but you are not obligated to do so.  If you
 * do not wish to do so, delete this exception statement from your
 * version.  If you delete this exception statement from all source
 * files in the program, then also delete it here.
 */

#ifndef IZWAVEFUNCTIONIDS_H_
#define IZWAVEFUNCTIONIDS_H_

#include <cstdint>

namespace ZWave
{

enum class ZWaveFunctionIds : uint8_t
{
    FUNC_ID_SERIAL_API_HELO = 0x01,
    SERIAL_API_GET_INIT_DATA = 0x02,
    SERIAL_API_APPL_NODE_INFORMATION = 0x03,
    APPLICATION_COMMAND_HANDLER = 0x04,
    ZW_GET_CONTROLLER_CAPABILITIES = 0x05,
    SERIAL_API_SET_TIMEOUTS = 0x06,
    SERIAL_API_GET_CAPABILITIES = 0x07,
    SERIAL_API_SOFT_RESET = 0x08,
    FUNC_ID_ZW_GET_PROTOCOL_VERSION = 0x09,
    FUNC_ID_SERIALAPI_STARTED = 0x0A,
    ZW_SEND_DATA_EX = 0x0E,
    ZW_SEND_DATA_MULTI_EX = 0x0F,
    ZW_SET_R_F_RECEIVE_MODE = 0x10,
    ZW_SET_SLEEP_MODE = 0x11,
    ZW_SEND_NODE_INFORMATION = 0x12,
    ZW_SEND_DATA = 0x13,
    ZW_SEND_DATA_MULTI = 0x14,
    ZW_GET_VERSION = 0x15,
    ZW_SEND_DATA_ABORT = 0x16,
    ZW_R_F_POWER_LEVEL_SET = 0x17,
    ZW_SEND_DATA_META = 0x18,
    ZW_SEND_DATA_GENERIC = 0x19,
    ZW_SEND_DATA_META_GENERIC = 0x1A,
    ZW_SET_ROUTING_INFO = 0x1B,
    ZW_GET_RANDOM = 0x1C,
    ZW_RANDOM = 0x1D,
    ZW_RF_POWER_LEVEL_REDISCOVERY_SET = 0x1E,
    MEMORY_GET_ID = 0x20,
    MEMORY_GET_BYTE = 0x21,
    MEMORY_PUT_BYTE = 0x22,
    MEMORY_GET_BUFFER = 0x23,
    MEMORY_PUT_BUFFER = 0x24,
    FUNC_ID_SERIAL_API_GET_APPL_HOST_MEMORY_OFFSET = 0x25,
    FUNC_ID_DEBUG_OUTPUT = 0x26,
    FLASH_AUTO_PROG_SET = 0x27,
    FUNC_ID_NVR_GET_VALUE = 0x28,
    NVM_GET_ID = 0x29,
    NVM_EXT_READ_LONG_BUFFER = 0x2A,
    NVM_EXT_WRITE_LONG_BUFFER = 0x2B,
    NVM_EXT_READ_LONG_BYTE = 0x2C,
    NVM_EXT_WRITE_LONG_BYTE = 0x2D,
    FUNC_ID_NVM_BACKUP_RESTORE = 0x2E,
    CLOCK_SET = 0x30,
    CLOCK_GET = 0x31,
    CLOCK_COMPARE = 0x32,
    RTC_TIMER_CREATE = 0x33,
    RTC_TIMER_READ = 0x34,
    RTC_TIMER_DELETE = 0x35,
    RTC_TIMER_CALL = 0x36,
    CLEAR_TX_TIMER = 0x37,
    GET_TX_TIMER = 0x38,
    CLEAR_NETWORK_STATS = 0x39,
    GET_NETWORK_STATS = 0x3A,
    GET_BACKGROUND_RSSI = 0x3B,
    ZW_SET_LISTEN_BEFORE_TALK_THRESH = 0x3C,
    ZW_REMOVE_NODEID = 0x3F,
    ZW_SET_LEARN_NODE_STATE = 0x40,
    ZW_GET_NODE_PROTOCOL_INFO = 0x41,
    ZW_SET_DEFAULT = 0x42,
    ZW_NEW_CONTROLLER = 0x43,
    ZW_REPLICATION_COMMAND_COMPLETE = 0x44,
    ZW_REPLICATION_SEND_DATA = 0x45,
    ZW_ASSIGN_RETURN_ROUTE = 0x46,
    ZW_DELETE_RETURN_ROUTE = 0x47,
    ZW_REQUEST_NODE_NEIGHBOR_UPDATE = 0x48,
    ZW_APPLICATION_UPDATE = 0x49,
    ZW_ADD_NODE_TO_NETWORK = 0x4A,
    ZW_REMOVE_NODE_FROM_NETWORK = 0x4B,
    ZW_CREATE_NEW_PRIMARY = 0x4C,
    ZW_CONTROLLER_CHANGE = 0x4D,
    ZW_ASSIGN_PRIORITY_ROUTE = 0x4F,
    ZW_SET_LEARN_MODE = 0x50,
    ZW_ASSIGN_SUC_RETURN_ROUTE = 0x51,
    ZW_ENABLE_SUC = 0x52,
    ZW_REQUEST_NETWORK_UPDATE = 0x53,
    ZW_SET_SUC_NODE_ID = 0x54,
    ZW_DELETE_SUC_RETURN_ROUTE = 0x55,
    ZW_GET_SUC_NODE_ID = 0x56,
    ZW_SEND_SUC_ID = 0x57,
    ZW_ASSIGN_SUC_PRIORITY_ROUTE = 0x58,
    ZW_REDISCOVERY_NEEDED = 0x59,
    ZW_REQUEST_NODE_NEIGHBOR_UPDATE_OPTIONS = 0x5A,
    ZW_SUPPORT_9600_ONLY = 0x5B, // only slaves
    ZW_REQUEST_NEW_ROUTE_DESTINATIONS = 0x5C, // only enhanced/routing slaves
    ZW_IS_NODE_WIHTIN_DIRECT_RANGE = 0x5D, // only enhanced/routing slaves
    ZW_EXPLORE_REQUEST_INCLUSION = 0x5E,
    ZW_EXPLORE_REQUEST_EXCLUSION = 0x5F,
    ZW_REQUEST_NODE_INFO = 0x60,
    ZW_REMOVE_FAILED_NODE_ID = 0x61,
    ZW_IS_FAILED_NODE = 0x62,
    ZW_REPLACE_FAILED_NODE = 0x63,
    FUNC_ID_ZW_IS_PRIMARY_CTRL = 0x66,
    FUNC_ID_ZW_AES_ECB = 0x67,
    TIMER_START = 0x70,
    TIMER_RESTART = 0x71,
    TIMER_CANCEL = 0x72,
    TIMER_CALL = 0x73,
    FIRMWARE_UPDATE = 0x78,
    GET_ROUTING_TABLE_LINE = 0x80,
    GET_T_X_COUNTER = 0x81,
    RESET_T_X_COUNTER = 0x82,
    STORE_NODE_INFO = 0x83,
    STORE_HOME_ID = 0x84,
    LOCK_ROUTE_RESPONSE = 0x90,
    ZW_SEND_DATA_ROUTE_DEMO = 0x91,
    ZW_GET_PRIORITY_ROUTE = 0x92,
    ZW_SET_PRIORITY_ROUTE = 0x93,
    SERIAL_API_TEST = 0x95,
    SERIAL_API_EXT = 0x98,
    SECURITY_S2 = 0x9C,
    SECURITY_EVENT = 0x9D,
    SERIAL_API_SLAVE_NODE_INFO = 0xA0, // ZW_CONTROLLER_BRIDGE only START
    APPLICATION_SLAVE_COMMAND_HANDLER = 0xA1,
    ZW_SEND_SLAVE_NODE_INFO = 0xA2,
    ZW_SEND_SLAVE_DATA = 0xA3,
    ZW_SET_SLAVE_LEARN_MODE = 0xA4,
    ZW_GET_VIRTUAL_NODES = 0xA5,
    ZW_IS_VIRTUAL_NODE = 0xA6,
    ZW_APPLICATION_COMMAND_HANLDER_BRIDGE = 0xA8,
    ZW_SEND_DATA_BRIDGE = 0xA9,
    ZW_SEND_DATA_META_BRIDGE = 0xAA,
    ZW_SEND_DATA_MULTI_BRIDGE = 0xAB,
    ZW_SET_WUT_TIMEOUT = 0xB4,
    ZW_WATCHDOG_ENABLE = 0xB6,
    ZW_WATCHDOG_DISABLE = 0xB7,
    ZW_WATCHDOG_CHECK = 0xB8,
    ZW_SET_EXT_INT_LEVEL = 0xB9,
    ZW_RF_POWERLEVEL_GET = 0xBA,
    ZW_GET_NEIGHBOR_COUNT = 0xBB,
    ZW_ARE_NODES_NEIGHBOURS = 0xBC,
    ZW_TYPE_LIBRARY = 0xBD,
    ZW_SEND_TEST_FRAME = 0xBE,
    ZW_GET_PROTOCOL_STATUS = 0xBF,
    ZW_SET_PROMISCUOUS_MODE = 0xD0,
    FUNC_ID_PROMISCUOUS_APPLICATION_COMMAND_HANDLER = 0xD1,
    WATCHDOG_START = 0xD2,
    WATCHDOG_STOP = 0xD3,
    ROUTING_MAX = 0xD4,
    FUNC_ID_IO_PORT_STATUS = 0xE5,
    FUNC_ID_IO_PORT = 0xE6,
    FUNC_ID_SERIAL_API_POWER_MANAGEMENT = 0xEE,
    FUNC_ID_SERIAL_API_READY = 0xEF,
    FUNC_ID_ZW_GET_ROUTING_MAX = 0xD5, // obsoleted/unimplemented?
    ZME_FREQ_CHANGE = 0xF2,
    ZME_BOOTLOADER_FLASH = 0xF4
};

}

#endif
