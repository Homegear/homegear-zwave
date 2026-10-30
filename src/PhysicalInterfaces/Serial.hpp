/* Copyright 2013-2019 Homegear GmbH */

#include "../GD.h"
//#include "Serial.h"
#include "../zwave/Cmd.h"

#define _SERIAL_HPP

namespace ZWave {

template<typename Impl> const std::map<unsigned char, std::string> Serial<Impl>::_zWaveControllerCapabilities = {
    {
        0x00, "SECONDARY"
    },
    {
        0x01, "OTHER"
    },
    {
        0x02, "MEMBER"
    },
    {
        0x03, "PRIMARY"
    },
    {
        0x04, "SUC"
    }
};

template<typename Impl> const std::map<unsigned char, std::string> Serial<Impl>::_zWaveInitCapabilities = {
    {
        0x00, "SLAVE"
    },
    {
        0x01, "TIMER"
    },
    {
        0x02, "SECONDARY"
    },
    {
        0x03, "SUC"
    }
};

template<typename Impl> const std::map<unsigned char, std::string> Serial<Impl>::_zWaveType6 = {
    {0x01, "GENERIC_CONTROLLER"},
    {0x02, "STATIC_CONTROLLER"},
    {0x03, "AV_CONTROL_POINT"},
    {0x04, "DISPLAY"},
    {0x05, "NETWORK_EXTENDER"},
    {0x06, "APPLIANCE"},
    {0x07, "SENSOR_NOTIFICATION"},
    {0x08, "THERMOSTAT"},
    {0x09, "WINDOW_COVERING"},
    {0x0F, "REPEATER_SLAVE"},
    {0x10, "SWITCH_BINARY"},
    {0x11, "SWITCH_MULTILEVEL"},
    {0x12, "SWITCH_REMOTE"},
    {0x13, "SWITCH_TOGGLE"},
    {0x15, "ZIP_NODE"},
    {0x16, "VENTILATION"},
    {0x17, "SECURITY_PANEL"},
    {0x18, "WALL_CONTROLLER"},
    {0x20, "SENSOR_BINARY"},
    {0x21, "SENSOR_MULTILEVEL"},
    {0x22, "WATER_CONTROL"},
    {0x30, "METER_PULSE"},
    {0x31, "METER"},
    {0x40, "ENTRY_CONTROL"},
    {0x50, "SEMI_INTEROPERABLE"},
    {0xA1, "SENSOR_ALARM"},
    {0xFF, "NON_INTEROPERABLE"}
};

template<typename Impl> const std::map<unsigned char, std::string> Serial<Impl>::_zWaveFunctionIds = {
    {0x01, "FUNC_ID_SERIAL_API_HELO"},
    {0x02, "SERIAL_API_GET_INIT_DATA"},
    {0x03, "SERIAL_API_APPL_NODE_INFORMATION"},
    {0x04, "APPLICATION_COMMAND_HANDLER"},
    {0x05, "ZW_GET_CONTROLLER_CAPABILITIES"},
    {0x06, "SERIAL_API_SET_TIMEOUTS"},
    {0x07, "SERIAL_API_GET_CAPABILITIES"},
    {0x08, "SERIAL_API_SOFT_RESET"},
    {0x09, "FUNC_ID_ZW_GET_PROTOCOL_VERSION"},
    {0x0A, "FUNC_ID_SERIALAPI_STARTED"},
    {0x0E, "ZW_SEND_DATA_EX"},
    {0x0F, "ZW_SEND_DATA_MULTI_EX"},
    {0x10, "ZW_SET_R_F_RECEIVE_MODE"},
    {0x11, "ZW_SET_SLEEP_MODE"},
    {0x12, "ZW_SEND_NODE_INFORMATION"},
    {0x13, "ZW_SEND_DATA"},
    {0x14, "ZW_SEND_DATA_MULTI"},
    {0x15, "ZW_GET_VERSION"},
    {0x16, "ZW_SEND_DATA_ABORT"},
    {0x17, "ZW_R_F_POWER_LEVEL_SET"},
    {0x18, "ZW_SEND_DATA_META"},
    {0x19, "ZW_SEND_DATA_GENERIC"},
    {0x1A, "ZW_SEND_DATA_META_GENERIC"},
    {0x1B, "ZW_SET_ROUTING_INFO"},
    {0x1C, "ZW_GET_RANDOM"},
    {0x1D, "ZW_RANDOM"},
    {0x1E, "ZW_RF_POWER_LEVEL_REDISCOVERY_SET"},
    {0x20, "MEMORY_GET_ID"},
    {0x21, "MEMORY_GET_BYTE"},
    {0x22, "MEMORY_PUT_BYTE"},
    {0x23, "MEMORY_GET_BUFFER"},
    {0x24, "MEMORY_PUT_BUFFER"},
    {0x25, "FUNC_ID_SERIAL_API_GET_APPL_HOST_MEMORY_OFFSET"},
    {0x26, "FUNC_ID_DEBUG_OUTPUT"},
    {0x27, "FLASH_AUTO_PROG_SET"},
    {0x28, "FUNC_ID_NVR_GET_VALUE"},
    {0x29, "NVM_GET_ID"},
    {0x2A, "NVM_EXT_READ_LONG_BUFFER"},
    {0x2B, "NVM_EXT_WRITE_LONG_BUFFER"},
    {0x2C, "NVM_EXT_READ_LONG_BYTE"},
    {0x2D, "NVM_EXT_WRITE_LONG_BYTE"},
    {0x2E, "FUNC_ID_NVM_BACKUP_RESTORE"},
    {0x30, "CLOCK_SET"},
    {0x31, "CLOCK_GET"},
    {0x32, "CLOCK_COMPARE"},
    {0x33, "RTC_TIMER_CREATE"},
    {0x34, "RTC_TIMER_READ"},
    {0x35, "RTC_TIMER_DELETE"},
    {0x36, "RTC_TIMER_CALL"},
    {0x37, "CLEAR_TX_TIMER"},
    {0x38, "GET_TX_TIMER"},
    {0x39, "CLEAR_NETWORK_STATS"},
    {0x3A, "GET_NETWORK_STATS"},
    {0x3B, "GET_BACKGROUND_RSSI"},
    {0x3C, "ZW_SET_LISTEN_BEFORE_TALK_THRESH"},
    {0x3F, "ZW_REMOVE_NODEID"},
    {0x40, "ZW_SET_LEARN_NODE_STATE"},
    {0x41, "ZW_GET_NODE_PROTOCOL_INFO"},
    {0x42, "ZW_SET_DEFAULT"},
    {0x43, "ZW_NEW_CONTROLLER"},
    {0x44, "ZW_REPLICATION_COMMAND_COMPLETE"},
    {0x45, "ZW_REPLICATION_SEND_DATA"},
    {0x46, "ZW_ASSIGN_RETURN_ROUTE"},
    {0x47, "ZW_DELETE_RETURN_ROUTE"},
    {0x48, "ZW_REQUEST_NODE_NEIGHBOR_UPDATE"},
    {0x49, "ZW_APPLICATION_UPDATE"},
    {0x4A, "ZW_ADD_NODE_TO_NETWORK"},
    {0x4B, "ZW_REMOVE_NODE_FROM_NETWORK"},
    {0x4C, "ZW_CREATE_NEW_PRIMARY"},
    {0x4D, "ZW_CONTROLLER_CHANGE"},
    {0x4F, "ZW_ASSIGN_PRIORITY_ROUTE"},
    {0x50, "ZW_SET_LEARN_MODE"},
    {0x51, "ZW_ASSIGN_SUC_RETURN_ROUTE"},
    {0x52, "ZW_ENABLE_SUC"},
    {0x53, "ZW_REQUEST_NETWORK_UPDATE"},
    {0x54, "ZW_SET_SUC_NODE_ID"},
    {0x55, "ZW_DELETE_SUC_RETURN_ROUTE"},
    {0x56, "ZW_GET_SUC_NODE_ID"},
    {0x57, "ZW_SEND_SUC_ID"},
    {0x58, "ZW_ASSIGN_SUC_PRIORITY_ROUTE"},
    {0x59, "ZW_REDISCOVERY_NEEDED"},
    {0x5A, "ZW_REQUEST_NODE_NEIGHBOR_UPDATE_OPTIONS"},
    {0x5B, "ZW_SUPPORT_9600_ONLY"},
    {0x5C, "ZW_REQUEST_NEW_ROUTE_DESTINATIONS"},
    {0x5D, "ZW_IS_NODE_WIHTIN_DIRECT_RANGE"},
    {0x5E, "ZW_EXPLORE_REQUEST_INCLUSION"},
    {0x5F, "ZW_EXPLORE_REQUEST_EXCLUSION"},
    {0x60, "ZW_REQUEST_NODE_INFO"},
    {0x61, "ZW_REMOVE_FAILED_NODE_ID"},
    {0x62, "ZW_IS_FAILED_NODE"},
    {0x63, "ZW_REPLACE_FAILED_NODE"},
    {0x66, "FUNC_ID_ZW_IS_PRIMARY_CTRL"},
    {0x67, "FUNC_ID_ZW_AES_ECB"},
    {0x70, "TIMER_START"},
    {0x71, "TIMER_RESTART"},
    {0x72, "TIMER_CANCEL"},
    {0x73, "TIMER_CALL"},
    {0x78, "FIRMWARE_UPDATE"},
    {0x80, "GET_ROUTING_TABLE_LINE"},
    {0x81, "GET_T_X_COUNTER"},
    {0x82, "RESET_T_X_COUNTER"},
    {0x83, "STORE_NODE_INFO"},
    {0x84, "STORE_HOME_ID"},
    {0x90, "LOCK_ROUTE_RESPONSE"},
    {0x91, "ZW_SEND_DATA_ROUTE_DEMO"},
    {0x92, "ZW_GET_PRIORITY_ROUTE"},
    {0x93, "ZW_SET_PRIORITY_ROUTE"},
    {0x95, "SERIAL_API_TEST"},
    {0x98, "SERIAL_API_EXT"},
    {0x9C, "SECURITY_S2"},
    {0x9D, "SECURITY_EVENT"},
    {0xA0, "SERIAL_API_SLAVE_NODE_INFO"},
    {0xA1, "APPLICATION_SLAVE_COMMAND_HANDLER"},
    {0xA2, "ZW_SEND_SLAVE_NODE_INFO"},
    {0xA3, "ZW_SEND_SLAVE_DATA"},
    {0xA4, "ZW_SET_SLAVE_LEARN_MODE"},
    {0xA5, "ZW_GET_VIRTUAL_NODES"},
    {0xA6, "ZW_IS_VIRTUAL_NODE"},
    {0xA8, "ZW_APPLICATION_COMMAND_HANLDER_BRIDGE"},
    {0xA9, "ZW_SEND_DATA_BRIDGE"},
    {0xAA, "ZW_SEND_DATA_META_BRIDGE"},
    {0xAB, "ZW_SEND_DATA_MULTI_BRIDGE"},
    {0xB4, "ZW_SET_WUT_TIMEOUT"},
    {0xB6, "ZW_WATCHDOG_ENABLE"},
    {0xB7, "ZW_WATCHDOG_DISABLE"},
    {0xB8, "ZW_WATCHDOG_CHECK"},
    {0xB9, "ZW_SET_EXT_INT_LEVEL"},
    {0xBA, "ZW_RF_POWERLEVEL_GET"},
    {0xBB, "ZW_GET_NEIGHBOR_COUNT"},
    {0xBC, "ZW_ARE_NODES_NEIGHBOURS"},
    {0xBD, "ZW_TYPE_LIBRARY"},
    {0xBE, "ZW_SEND_TEST_FRAME"},
    {0xBF, "ZW_GET_PROTOCOL_STATUS"},
    {0xD0, "ZW_SET_PROMISCUOUS_MODE"},
    {0xD1, "FUNC_ID_PROMISCUOUS_APPLICATION_COMMAND_HANDLER"},
    {0xD2, "WATCHDOG_START"},
    {0xD3, "WATCHDOG_STOP"},
    {0xD4, "ROUTING_MAX"},
    {0xD5, "FUNC_ID_ZW_GET_ROUTING_MAX"},
    {0xE5, "FUNC_ID_IO_PORT_STATUS"},
    {0xE6, "FUNC_ID_IO_PORT"},
    {0xEE, "FUNC_ID_SERIAL_API_POWER_MANAGEMENT"},
    {0xEF, "FUNC_ID_SERIAL_API_READY"},
    {0xF2, "ZME_FREQ_CHANGE"},
    {0xF4, "ZME_BOOTLOADER_FLASH"}
};

template<class Impl>
Serial<Impl>::Serial(std::shared_ptr<BaseLib::Systems::PhysicalInterfaceSettings> settings) : IZWaveInterface(settings),
                                                                                              _virtualNodes(29, 0),
                                                                                              _nodesList(29, 0),
                                                                                              _initComplete(false),
                                                                                              serialImplementation(this),
                                                                                              _callbackID(1),
                                                                                              _sequenceNo(0),
                                                                                              Security0(this),
                                                                                              Security2(this),
                                                                                              HighLevel(this),
                                                                                              retryno(0),
                                                                                              infoNode(0),
                                                                                              m_processPacketsThreadsPool(this),
                                                                                              m_tryToSendWorker(this),
                                                                                              waitingThread(this) {
  queues.SetSerialInterface(this);

  networkAdmin.serial = this;
  networkAdmin._out.init(_bl);
  networkAdmin._out.setPrefix("Module ZWave: Network Management: ");

  Security0._out.init(_bl);
  Security0._out.setPrefix("Module ZWave: Security0: ");

  Security2._out.init(_bl);
  Security2._out.setPrefix("Module ZWave: Security2: ");

  HighLevel._out.init(_bl);
  HighLevel._out.setPrefix("Module ZWave: HL: ");

  if (settings->listenThreadPriority == -1) {
    settings->listenThreadPriority = 0;
    settings->listenThreadPolicy = SCHED_OTHER;
  }

  psk = GD::bl->hf.getUBinary(settings->password);

  // just ensure that the psk is of the correct size
  const int len = psk.size();
  if (len > 16) {
    psk.resize(16);
    _out.printInfo("The password is too long. Truncating.");
  } else if (len < 16) {
    static const uint8_t defpass[16] = {0xA1, 0x13, 0xB3, 0x12, 0x18, 0x0C, 0x06, 0xA8, 0xC5, 0xE1, 0xD0, 0x72, 0x11, 0x34, 0x1A, 0xCC};
    psk.resize(16);
    std::copy(defpass + len, defpass + 16, psk.begin() + len);
    if (len > 0)
      _out.printInfo("The password is too short. Completing.");
    else
      _out.printInfo("No password is set. Setting a default password. Please ensure a password is set!");
  }

  pskS21 = GD::bl->hf.getUBinary(settings->passwordS21);
  if (pskS21.size() > 16) {
    pskS21.resize(16);
    _out.printInfo("The S2 password, level 1, is too long. Truncating.");
  } else if (pskS21.size() < 16) {
    const int S2psklen = pskS21.size();
    static const uint8_t defpass[16] = {0xB7, 0x76, 0xA2, 0x55, 0x38, 0x1C, 0xA8, 0xB2, 0x93, 0xE2, 0xA2, 0x77, 0xC1, 0x24, 0x77, 0x31};
    pskS21.resize(16);
    std::copy(defpass + S2psklen, defpass + 16, pskS21.begin() + S2psklen);
    if (S2psklen > 0)
      _out.printInfo("The S2 password, level 1, is too short. Completing.");
    else
      _out.printInfo("No password is set for S2, level 1. Setting a default password. Please ensure a password is set!");
  }

  pskS22 = GD::bl->hf.getUBinary(settings->passwordS22);
  if (pskS22.size() > 16) {
    pskS22.resize(16);
    _out.printInfo("The S2 password, level 2, is too long. Truncating.");
  } else if (pskS22.size() < 16) {
    const int S2psklen = pskS22.size();
    static const uint8_t defpass[16] = {0x54, 0x32, 0x94, 0xA3, 0x4C, 0x8E, 0x9C, 0xA1, 0x84, 0x7C, 0x7E, 0x56, 0xA9, 0x71, 0xE2, 0x7D};
    pskS22.resize(16);
    std::copy(defpass + S2psklen, defpass + 16, pskS22.begin() + S2psklen);
    if (S2psklen > 0)
      _out.printInfo("The S2 password, level 2, is too short. Completing.");
    else
      _out.printInfo("No password is set for S2, level 2. Setting a default password. Please ensure a password is set!");
  }

  pskS23 = GD::bl->hf.getUBinary(settings->passwordS23);
  if (pskS23.size() > 16) {
    pskS23.resize(16);
    _out.printInfo("The S2 password, level 3, is too long. Truncating.");
  } else if (pskS23.size() < 16) {
    const int S2psklen = pskS23.size();
    static const uint8_t defpass[16] = {0x67, 0x8C, 0xBC, 0x9E, 0x73, 0x98, 0xA8, 0xD1, 0x81, 0x73, 0x92, 0xF1, 0x21, 0xFC, 0x61, 0xDD};
    pskS23.resize(16);
    std::copy(defpass + S2psklen, defpass + 16, pskS23.begin() + S2psklen);
    if (S2psklen > 0)
      _out.printInfo("The S2 password, level 3, is too short. Completing.");
    else
      _out.printInfo("No password is set for S2, level 3. Setting a default password. Please ensure a password is set!");
  }

  Security2.ResetPasswords();

  std::string name = _settings->id + ".neighbors";
  auto val = GD::family->getFamilySetting(name);
  if (val) {
    std::lock_guard<std::mutex> lock(_servicesMutex);
    ZWAVEService &service = services[1];
    service.neighbors.resize(val->binaryValue.size());
    std::copy(val->binaryValue.begin(), val->binaryValue.end(), service.neighbors.begin());
  }

  name = _settings->id + ".routeNodes";
  val = GD::family->getFamilySetting(name);
  if (val) {
    std::lock_guard<std::mutex> lock(_servicesMutex);
    ZWAVEService &service = services[1];
    service.routeNodes.resize(val->binaryValue.size());
    std::copy(val->binaryValue.begin(), val->binaryValue.end(), service.routeNodes.begin());
  }

  //_bl->threadManager.start(waitingThread, true, &Serial::waitForCmdThread, this);
  waitingThread.Start();

  m_tryToSendWorker.Start();
  m_processPacketsThreadsPool.Start();

  _out.setPrefix(GD::out.getPrefix() + "Z-Wave serial module \"" + settings->id + "\": ");
}

template<class Impl>
Serial<Impl>::~Serial() {
  _stopCallbackThread = true;

  _out.printInfo("Joining init thread");
  _bl->threadManager.join(_initThread);

  serialImplementation.SetStopped(false); // ensure it's really stopped

  stopListening();

  /*
  waitThreadWaitingEvent.SetFlag();
  waitThreadWaitingEvent.NotifyOne();

  StartWaiting(0, 0);

  waitThreadCv.notify_all();
  NotifyCmdFinished();
  _bl->threadManager.join(waitingThread);
  */

  waitingThread.Stop();

  AbortHeal();
  _bl->threadManager.join(healThread);

  m_tryToSendWorker.Stop();

  m_processPacketsThreadsPool.Stop();
}

template<class Impl>
void Serial<Impl>::saveSettingToDatabase(std::string setting, std::vector<uint8_t> &value) {
  try {
    if (setting.empty())
      return;
    Database::DataRow data;
    std::string name = _settings->id + '.' + setting;
    data.push_back(std::shared_ptr<Database::DataColumn>(new Database::DataColumn(_familyId)));
    data.push_back(std::shared_ptr<Database::DataColumn>(new Database::DataColumn(1000)));
    data.push_back(std::shared_ptr<Database::DataColumn>(new Database::DataColumn(name)));
    data.push_back(std::shared_ptr<Database::DataColumn>(new Database::DataColumn(_familyId)));
    data.push_back(std::shared_ptr<Database::DataColumn>(new Database::DataColumn(1000)));
    data.push_back(std::shared_ptr<Database::DataColumn>(new Database::DataColumn(name)));
    data.push_back(std::shared_ptr<Database::DataColumn>(new Database::DataColumn()));
    data.push_back(std::shared_ptr<Database::DataColumn>(new Database::DataColumn()));
    data.push_back(std::shared_ptr<Database::DataColumn>(new Database::DataColumn(value)));
    _bl->db->saveFamilyVariableAsynchronous(_familyId, data);
  }
  catch (const std::exception &ex) {
    _bl->out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
  }
}

template<class Impl>
bool Serial<Impl>::IsFunctionSupported(int32_t funcID) const {
  return std::binary_search(_supportedFunctions.begin(), _supportedFunctions.end(), funcID);
}

template<class Impl>
void Serial<Impl>::setup(int32_t userID, int32_t groupID, bool setPermissions) {
  try {
    if (setPermissions)
      setDevicePermission(userID, groupID);
  }
  catch (const std::exception &ex) {
    _out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
  }
}

template<class Impl>
void Serial<Impl>::RetryInit() {
  int cnt = 0;
  while (!_initComplete && ++cnt < 20 && !_stopCallbackThread) {
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    init();
  }
  if (!_initComplete) {
    serialImplementation.SetStopped();
  }
}

template<class Impl>
void Serial<Impl>::startListening() {
  bool error = false;

  try {
    stopListening();

    if (Impl::IsLocal()) {
      if (_settings->device.empty()) {
        _out.printError("Error: No device defined for Z-Wave module. Please specify it in \"z-wave.conf\".");
        return;
      }
    } else {
      _myAddress = GD::family->getCentral()->getAddress();

      if (_settings->host.empty() || _settings->port.empty() || _settings->caFile.empty() || _settings->certFile.empty() || _settings->keyFile.empty()) {
        _out.printError("Error: Configuration of Homegear Gateway is incomplete. Please correct it in \"z-wave.conf\".");

        /*
        if (_settings->host.empty()) _out.printError("Error: Host is empty");
        if (_settings->port.empty()) _out.printError("Error: Port is empty");
        if (_settings->caFile.empty()) _out.printError("Error: CA file is empty");
        if (_settings->certFile.empty()) _out.printError("Error: cert file is empty");
        if (_settings->keyFile.empty()) _out.printError("Error: key file is empty");
        */

        return;
      }
    }

    // Experimental, does not seem to work as intended
    //SoftResetStickWait();

    serialImplementation.Reset();
    if (!serialImplementation.Open()) {
      //TODO: start the thread nevertheless, might open the device when available?

      if (!Impl::IsLocal()) // for non-local devices, do that
      {
        _out.printWarning("Warning: Interface not connected, listening nevertheless");
        _stopCallbackThread = false;

        if (_settings->listenThreadPriority > -1)
          _bl->threadManager.start(_listenThread, true, _settings->listenThreadPriority, _settings->listenThreadPolicy, &Impl::listen, &serialImplementation);
        else
          _bl->threadManager.start(_listenThread, true, &Impl::listen, &serialImplementation);

        IZWaveInterface::startListening();
      } else
        _out.printWarning("Warning: Could not open interface");

      return;
    }

    _stopCallbackThread = false;

    if (Impl::IsLocal())
      serialImplementation.EmptyReadBuffers();

    if (_settings->listenThreadPriority > -1)
      _bl->threadManager.start(_listenThread, true, _settings->listenThreadPriority, _settings->listenThreadPolicy, &Impl::listen, &serialImplementation);
    else
      _bl->threadManager.start(_listenThread, true, &Impl::listen, &serialImplementation);

    IZWaveInterface::startListening();

    RetryInit();
  }
  catch (const std::exception &ex) {
    error = true;
    _out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
  }

  try {
    if (error) {
      _out.printWarning("Warning: Interface not connected, listening nevertheless");
      _stopCallbackThread = false;

      if (_settings->listenThreadPriority > -1)
        _bl->threadManager.start(_listenThread, true, _settings->listenThreadPriority, _settings->listenThreadPolicy, &Impl::listen, &serialImplementation);
      else
        _bl->threadManager.start(_listenThread, true, &Impl::listen, &serialImplementation);

      IZWaveInterface::startListening();
    }
  }
  catch (const std::exception &ex) {
    _out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
  }
}

template<class Impl>
void Serial<Impl>::ResetStick() {
  try {
    if (!IsFunctionSupported((uint8_t)ZWaveFunctionIds::ZW_SET_DEFAULT))
      return;

    std::vector<uint8_t> response;
    std::vector<uint8_t> data = std::vector<uint8_t>{(uint8_t)ZWaveResponseCodes::SOF, 4, uint8_t(ZWaveDirection::REQ), (uint8_t)ZWaveFunctionIds::ZW_SET_DEFAULT, 1, 0};
    addCrc8(data);
    getResponse(0x0042, data, response);
  }
  catch (const std::exception &ex) {
    GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
  }
}

template<class Impl>
void Serial<Impl>::SoftResetStick() {
  try {
    if (!IsFunctionSupported((uint8_t)ZWaveFunctionIds::SERIAL_API_SOFT_RESET))
      return;

    _out.printInfo("Stick Soft Reset");
    //std::vector<uint8_t> response;
    std::vector<uint8_t> data = std::vector<uint8_t>{(uint8_t)ZWaveResponseCodes::SOF, 4, uint8_t(ZWaveDirection::REQ), (uint8_t)ZWaveFunctionIds::SERIAL_API_SOFT_RESET, 0, 0};
    addCrc8(data);
    //getResponse(0x0008, data, response);
    rawSend(data);
  }
  catch (const std::exception &ex) {
    GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
  }
}

template<class Impl>
void Serial<Impl>::SoftResetStickWait() {
  try {
    if (Impl::IsLocal()) {
      bool isOpenTry = isOpen();
      if (!isOpenTry)
        isOpenTry = serialImplementation.Open();

      if (isOpenTry) {
        serialImplementation.sendNack();
        SoftResetStick();
        serialImplementation.Close();
        std::this_thread::sleep_for(std::chrono::milliseconds(1500));
        serialImplementation.Reset();
        std::this_thread::sleep_for(std::chrono::milliseconds(3000));
      }

      //Note:
      //USB modules will do a disconnect - connect when this command is issued. This means that the
      //module may get a new address on the USB bus. This will make the old file handle to the USB serial
      //interface invalid.
    }
  }
  catch (const std::exception &ex) {
    GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
  }
}

template<class Impl>
void Serial<Impl>::stopListening() {
  try {
    if (!_stopped) {
      _stopCallbackThread = true;
      _bl->threadManager.join(_listenThread);
      serialImplementation.SetStopped();
      _initComplete = false;

      serialImplementation.Close();

      //int nrThreads = detachedThreads;
      //_out.printInfo("There are still " + std::to_string(nrThreads) + " detached threads running");

      IZWaveInterface::stopListening();
    }
  }
  catch (const std::exception &ex) {
    _out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
  }
}

template<class Impl>
bool Serial<Impl>::init() {
  if (_stopCallbackThread)
    return false;

  try {
    _out.printInfo("Info: Initializing interface");

    int cnt = 0; // to prevent an endless loop in some odd cases

    do {
      serialImplementation.sendNack();  // to clear buffer

      serialImplementation.EmptyReadBuffers(30);
      serialImplementation.sendNack();  // to clear buffer
      ++cnt;
    } while (cnt < 2 && !_stopCallbackThread);

    if (_stopCallbackThread)
      return false;

    // comment it, it's used to reset the stick!!!!
    //ResetStick();

    std::vector<uint8_t> response;

    //{{{ SERIAL_API_GET_CAPABILITIES
    std::vector<uint8_t> data = std::vector<uint8_t>{(uint8_t)ZWaveResponseCodes::SOF, 3, uint8_t(ZWaveDirection::REQ), (uint8_t)ZWaveFunctionIds::SERIAL_API_GET_CAPABILITIES, 0};
    addCrc8(data);
    getResponse(0x0107, data, response);
    if (response.size() < 45) {
      _out.printError("Error in response to SERIAL_API_GET_CAPABILITIES: " + BaseLib::HelperFunctions::getHexString(data));
      return false;
    }

    if (response.size() >= 5) {
      _version = response.at(4);
      if (response.size() >= 6)
        _revision = response.at(5);
    }

    _manufacturerId = int16_t(response.at(6) << 8) + response.at(7);
    _productType = int16_t(response.at(8) << 8) + response.at(9);
    _productId = int16_t(response.at(10) << 8) + response.at(11);

    _out.printInfo("Info: Connected to Z-Wave module. Version: " + std::to_string(_version) + " Revision: " + std::to_string(_revision) + " Manufacturer ID: " + BaseLib::HelperFunctions::getHexString((int32_t)_manufacturerId) + " Product type: "
                       + BaseLib::HelperFunctions::getHexString((int32_t)_productType) + " Product ID: " + BaseLib::HelperFunctions::getHexString((int32_t)_productId));
    std::string supportedFunctions = "Info: Supported functions:";
    supportedFunctions.reserve(2048);

    _supportedFunctions.clear();
    for (int32_t i = 0; i < 32; i++) {
      if (supportedFunctions.size() + 100 > supportedFunctions.capacity())
        supportedFunctions.reserve(supportedFunctions.capacity() + 2048);
      uint8_t byte = response.at(i + 12);
      for (int32_t j = 0; j < 8; j++) {
        if (byte & (1 << j)) {
          int32_t functionId = i * 8 + j + 1;
          auto functionIterator = _zWaveFunctionIds.find(functionId);
          if (functionIterator == _zWaveFunctionIds.end())
            supportedFunctions += " UNKNOWN[" + BaseLib::HelperFunctions::getHexString(functionId) + "]";
          else
            supportedFunctions += " " + functionIterator->second;

          _supportedFunctions.push_back(functionId);
        }
      }
    }

    std::sort(_supportedFunctions.begin(), _supportedFunctions.end());
    _out.printInfo(supportedFunctions);
    //}}}

    //{{{ ZW_GET_CONTROLLER_CAPS
    data = std::vector<uint8_t>{(uint8_t)ZWaveResponseCodes::SOF, 3, uint8_t(ZWaveDirection::REQ), (uint8_t)ZWaveFunctionIds::ZW_GET_CONTROLLER_CAPABILITIES, 0};
    addCrc8(data);
    getResponse(0x0105, data, response);
    if (response.size() < 6) {
      _out.printError("Error in response to ZW_GET_CONTROLLER_CAPS: " + BaseLib::HelperFunctions::getHexString(data));
      return false;
    }
    _Caps = response.at(4);

    std::string capabilities = "Info: Controller capabilities:";
    for (int32_t i = 0; i < 8; i++) {
      if (_Caps & (1 << i)) {
        auto functionIterator = _zWaveControllerCapabilities.find(i);
        if (functionIterator == _zWaveControllerCapabilities.end())
          capabilities += " UNKNOWN[" + BaseLib::HelperFunctions::getHexString(i) + "]";
        else
          capabilities += " " + functionIterator->second;
      }
    }
    _out.printInfo(capabilities);
    //}}}


    //{{{ SERIAL_API_GET_INIT_DATA
    data = std::vector<uint8_t>{(uint8_t)ZWaveResponseCodes::SOF, 3, uint8_t(ZWaveDirection::REQ), (uint8_t)ZWaveFunctionIds::SERIAL_API_GET_INIT_DATA, 0};
    addCrc8(data);
    getResponse(0x0102, data, response);

    if (response.size() >= 5) {
      _initVersion = response.at(4);
      if (response.size() >= 6)
        _initCaps = response.at(5);
    }

    if (response.size() < 29 + 7 || 29 != response.at(6)) {
      _out.printError("Error in response to SERIAL_API_GET_INIT_DATA: " + BaseLib::HelperFunctions::getHexString(data));
      return false;
    }

    capabilities = "Info: Init capabilities:";
    for (int32_t i = 0; i < 8; i++) {
      if (_Caps & (1 << i)) {
        auto functionIterator = _zWaveInitCapabilities.find(i);
        if (functionIterator == _zWaveInitCapabilities.end())
          capabilities += " UNKNOWN[" + BaseLib::HelperFunctions::getHexString(i) + "]";
        else
          capabilities += " " + functionIterator->second;
      }
    }
    _out.printInfo(capabilities);
    //}}}

    //{{{ MEMORY_GET_ID
    data = std::vector<uint8_t>{(uint8_t)ZWaveResponseCodes::SOF, 3, uint8_t(ZWaveDirection::REQ), (uint8_t)ZWaveFunctionIds::MEMORY_GET_ID, 0};
    addCrc8(data);
    getResponse(0x0120, data, response);
    if (response.size() < 10) {
      _out.printError("Error in response to MEMORY_GET_ID: " + BaseLib::HelperFunctions::getHexString(data));
      return false;
    }
    _homeId = (response.at(4) << 24) | (response.at(5) << 16) | (response.at(6) << 8) | response.at(7);
    _controlNodeId = response.at(8);
    _out.printInfo("Info: Home ID: " + BaseLib::HelperFunctions::getHexString(_homeId, 8) + ", control node ID: " + BaseLib::HelperFunctions::getHexString(_controlNodeId, 2));

    if (1 != _controlNodeId) {
      _out.printError("Control node ID different than 1: " + BaseLib::HelperFunctions::getHexString(_controlNodeId, 2));
      return false;
    }
    //}}}


    //{{{ ZW_GET_SUC_NODE_ID
    if (IsFunctionSupported((uint8_t)ZWaveFunctionIds::ZW_GET_SUC_NODE_ID)) {
      data = std::vector<uint8_t>{1, 3, uint8_t(ZWaveDirection::REQ), (uint8_t)ZWaveFunctionIds::ZW_GET_SUC_NODE_ID, 0};
      addCrc8(data);
      getResponse(0x0156, data, response);
      if (response.size() < 5) {
        _out.printError("Error in response to ZW_GET_SUC_NODE_ID: " + BaseLib::HelperFunctions::getHexString(data));
        return false;
      }
      _sucNodeId = response.at(4);
      _out.printInfo("Info: SUC node ID: " + BaseLib::HelperFunctions::getHexString(_sucNodeId, 2));
      if (0 != _sucNodeId && _controlNodeId != _sucNodeId) {
        _out.printError("Static Update Controller node ID different than 0 or controller id: " + BaseLib::HelperFunctions::getHexString(_sucNodeId, 2));
        return false;
      }
    }

    if (/*0 == _sucNodeId &&*/ IsFunctionSupported((uint8_t)ZWaveFunctionIds::ZW_ENABLE_SUC) && IsFunctionSupported((uint8_t)ZWaveFunctionIds::ZW_SET_SUC_NODE_ID)) {
      // enable SUC
      //
      _out.printInfo("Info: Enabling SUC");

      // SOF, LEN, REQ, FUNC, 1, node id server type, crc
      // node id server type, SUC = 0, SIS = 1
      data = std::vector<uint8_t>{1, 5, uint8_t(ZWaveDirection::REQ), (uint8_t)ZWaveFunctionIds::ZW_ENABLE_SUC, 1, 1, 0};
      addCrc8(data);
      getResponse(0x0152, data, response);

      // set SUC node ID
      _out.printInfo("Info: Set SUC node ID");

      // SOF, LEN, REQ, FUNC, controller node ID, true = 1 - means 'set it', 0 = no low power, node id server type, crc
      data = std::vector<uint8_t>{1, 7, uint8_t(ZWaveDirection::REQ), (uint8_t)ZWaveFunctionIds::ZW_SET_SUC_NODE_ID, _controlNodeId, 1, 0, 1, 0};
      addCrc8(data);
      getResponse(0x0154, data, response);

      if (response.size() >= 6) {
        if (response[4]) // should I check the value?
          _sucNodeId = _controlNodeId;
        else
          _out.printError("Error in response to set SUC node ID");
      } else
        _out.printError("Could not set SUC node ID");
    }
    //}}}

    //{{{ ZWAVE_GET_VIRTUAL_NODES
    if (IsFunctionSupported((uint8_t)ZWaveFunctionIds::ZW_GET_VIRTUAL_NODES)) {
      data = std::vector<uint8_t>{(uint8_t)ZWaveResponseCodes::SOF, 3, uint8_t(ZWaveDirection::REQ), (uint8_t)ZWaveFunctionIds::ZW_GET_VIRTUAL_NODES, 0};
      addCrc8(data);
      getResponse(0x01A5, data, response);
      if (response.size() < 29 + 5) {
        _out.printError("Error in response to ZWAVE_GET_VIRTUAL_NODES: " + BaseLib::HelperFunctions::getHexString(data));
        return false;
      }
      _out.printInfo("Info: Virtual Nodes: " + BaseLib::HelperFunctions::getHexString(_virtualNodes));
    }
    //}}}

    //{{{ ZW_GET_RANDOM
    // needed for seeding the S2 random number generator
    if (IsFunctionSupported((uint8_t)ZWaveFunctionIds::ZW_GET_RANDOM)) {
      data = std::vector<uint8_t>{(uint8_t)ZWaveResponseCodes::SOF, 4, uint8_t(ZWaveDirection::REQ), (uint8_t)ZWaveFunctionIds::ZW_GET_RANDOM, 0x20, 0};
      addCrc8(data);
      getResponse(0x011C, data, response);
      if (response.size() < 39) // 32 + 6 + one byte for crc
      {
        _out.printError("Error in response to ZW_GET_RANDOM: " + BaseLib::HelperFunctions::getHexString(data));
        return false;
      }
      // 32 bytes
      std::copy(response.begin() + 6, response.end() - 1, _random.begin());
      //_out.printInfo("Info: Random: " + BaseLib::HelperFunctions::getHexString(_random));
    }
    //}}}

    //{{{ SERIAL_API_SET_TIMEOUTS
    if (IsFunctionSupported((uint8_t)ZWaveFunctionIds::SERIAL_API_SET_TIMEOUTS)) {
      data = std::vector<uint8_t>{(uint8_t)ZWaveResponseCodes::SOF, 5, uint8_t(ZWaveDirection::REQ), (uint8_t)ZWaveFunctionIds::SERIAL_API_SET_TIMEOUTS, 0x64, 0x0F, 0};
      addCrc8(data);
      int cntn = 0;
      do {
        getResponse(0x0106, data, response);
      } while ((response.size() < 7 || response.at(4) != 0x64 || response.at(5) != 0x0F) && ++cntn < 5);

      if (response.size() < 7 || response.at(4) != 0x64 || response.at(5) != 0x0F) {
        _out.printError("Error in response to SERIAL_API_SET_TIMEOUTS: " + BaseLib::HelperFunctions::getHexString(data));
        _out.printError("The response was: " + BaseLib::HelperFunctions::getHexString(response));
        return false;
      }
    }
    //}}}

    //{{{ SERIAL_API_APPL_NODE_INFORMATION
    if (IsFunctionSupported((uint8_t)ZWaveFunctionIds::SERIAL_API_APPL_NODE_INFORMATION)) {
      //TODO: Maybe also add the following:
      //5E - COMMAND_CLASS_ZWAVEPLUS_INFO
      //22 - COMMAND_CLASS_APPLICATION_STATUS
      //59 - COMMAND_CLASS_ASSOCIATION_GRP_INFO

      // options          , generic device           , specific device
      //NODEINFO_LISTENING, GENERIC_STATIC_CONTROLLER, SPECIFIC_STATIC_CONTROLLER, 0
      data = std::vector<uint8_t>{(uint8_t)ZWaveResponseCodes::SOF, 24, // length, don't forget to update
                                  uint8_t(ZWaveDirection::REQ), (uint8_t)ZWaveFunctionIds::SERIAL_API_APPL_NODE_INFORMATION, 1, 2, 1,
                                  17, // length
          /*0x5E,*/ // ZWave+
                                  0x55, //transport
                                  0x6C, // supervision
                                  0x98, // security, of course
                                  0x9F, // S2 security
                                  0x86, // command class version
                                  0x8f, //multi cmd
                                  0x56, // crc16 encapsulation
                                  0x8A, // time
                                  0xEF, // marker, after this controlled classes follow
                                  0x34, // network management inclusion
                                  0x84, // wakeup
                                  0x70, // configuration
                                  0x60, // multi channel
                                  0x72, // manufacturer
                                  0x85, // association
                                  0x8E, // multi channel association
                                  0x80, // battery
                                  0 // last place for crc
      };
      addCrc8(data);
      if (!rawSendWaitAck(data)) {
        _out.printError("Error in response to SERIAL_API_APPL_NODE_INFORMATION: " + BaseLib::HelperFunctions::getHexString(data));
        return false;
      }
    }
    //}}}


    // get protocol info
    for (int byte = 0; byte < 29; ++byte) {
      for (int bit = 0; bit < 8; ++bit) {
        uint8_t nodeID = 8 * byte + bit + 1;
        if (_nodesList.at(byte) & (0x01 << bit)) {
          if (!VirtualNode(nodeID)) {
            if (!CreateNode(nodeID))
              return false;
          }
        } else if (networkAdmin._networkManagement) {
          {
            std::unique_lock<std::mutex> lock(_servicesMutex);
            auto it = services.find(nodeID);
            if (it != services.end()) {
              if (GD::family)
                GD::family->deletePeer(&it->second);
              services.erase(it);
              lock.unlock();
              queues.RemoveQueueFor(nodeID);
              queues.ResetSecureCount(nodeID);
              lock.lock();
            }

            for (uint16_t epid = 1; epid <= 0xEF; ++epid) {
              const uint16_t id = GetFakeAddress(nodeID, epid);

              auto epit = services.find(id);
              if (epit != services.end()) {
                if (GD::family)
                  GD::family->deletePeer(&epit->second);
                services.erase(epit);
              }
            }
          }
        }
      }
    }

    for (int byte = 0; byte < 29; ++byte) {
      for (int bit = 0; bit < 8; ++bit) {
        uint8_t nodeID = 8 * byte + bit + 1;
        if (_nodesList.at(byte) & (0x01 << bit)) {
          if (!VirtualNode(nodeID)) {
            std::unique_lock<std::mutex> lock(_servicesMutex);
            if (1 != nodeID && !services[nodeID].IsWakeupDevice()) {
              lock.unlock();
              // try ZW_REQUEST_NODE_INFO

              {
                infoReadyEvent.ResetFlag();

                retryno = 0;
                RequestNodeInfo(nodeID);

                infoReadyEvent.WaitSeconds(10);
              }
            }
          }
        }
      }
    }

    _initComplete = true;

    //networkAdmin.RequestIsNodeFailed();

    tryToSend(0, false);

    return true;
  }
  catch (const std::exception &ex) {
    _out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
  }

  return false;
}

template<class Impl>
void Serial<Impl>::reconnect() {
  try {
    SoftResetStickWait();

    serialImplementation.Close();
    _initComplete = false;
    if (!serialImplementation.Open()) {
      _out.printWarning("Warning: Could not open interface");

      return;
    }

    _bl->threadManager.join(_initThread);
    _bl->threadManager.start(_initThread, true, &Serial::RetryInit, this);
  }
  catch (const std::exception &ex) {
    _out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
  }
}

template<class Impl>
void Serial<Impl>::reconnectNoClose() {
  try {
    _initComplete = false;
    _bl->threadManager.join(_initThread);
    _bl->threadManager.start(_initThread, true, &Serial::RetryInit, this);
  }
  catch (const std::exception &ex) {
    _out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
  }
}

template<class Impl>
void Serial<Impl>::SetVersionForClass(uint32_t addr, uint8_t cls, uint8_t version, uint8_t epid) {
  try {
    bool isMultiChannel = false;
    ZWAVEService service;

    addr = GetFakeAddress(addr, epid);

    {
      std::lock_guard<std::mutex> lock(_servicesMutex);

      if (services.find(addr) != services.end()) {
        services[addr].SetVersionForClass(cls, version);

        if (!epid) {
          service = services[addr];
          isMultiChannel = service.SupportsMulti();
        }
      }
    }

    if (isMultiChannel) {
      assert(service.GetEndPointID() == 0);

      ZWAVECommands::VersionCommandClassReport report;
      report.SetValue(cls);
      report.SetVersion(version);
      std::vector<uint8_t> pack = report.GetEncoded();

      if (service.endPoints.empty()) {
        for (uint8_t endPoint = 1; endPoint <= service.nrEndpoints; ++endPoint) {
          uint8_t epaddr = GetFakeAddress(addr, endPoint);
          {
            std::lock_guard<std::mutex> lock(_servicesMutex);
            // if the channel supports the version class, the version should be retrieved from the channel
            // also the version might be already set from somewhere else, do not set it again
            if (services.find(epaddr) == services.end() || services[epaddr].SupportsVersion() || (services[epaddr].IsClassVersionRetrieved(cls) && services[epaddr].GetSupportedClassVersion(cls) == version))
              continue;
          }

          _out.printInfo(
              "Set class version " + std::to_string(version) + " for end point: " + std::to_string(endPoint) + " from parent " + BaseLib::HelperFunctions::getHexString(int(addr)) + " for class " + BaseLib::HelperFunctions::getHexString(int(cls)));

          IZWaveInterface::processPacket(addr, endPoint, pack, 0, 0);
        }

      } else {
        for (uint8_t endPoint: service.endPoints) {
          uint8_t epaddr = GetFakeAddress(addr, endPoint);
          {
            std::lock_guard<std::mutex> lock(_servicesMutex);
            // if the channel supports the version class, the version should be retrieved from the channel
            // also the version might be already set from somewhere else, do not set it again
            if (services.find(epaddr) == services.end() || services[epaddr].SupportsVersion() || (services[epaddr].IsClassVersionRetrieved(cls) && services[epaddr].GetSupportedClassVersion(cls) == version))
              continue;
          }

          _out.printInfo(
              "Set class version " + std::to_string(version) + " for end point: " + std::to_string(endPoint) + " from parent " + BaseLib::HelperFunctions::getHexString(int(addr)) + " for class " + BaseLib::HelperFunctions::getHexString(int(cls)));

          IZWaveInterface::processPacket(addr, endPoint, pack, 0, 0);
        }
      }
    }
  }
  catch (const std::exception &ex) {
    GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
  }
}

template<class Impl>
void Serial<Impl>::getResponse(uint16_t packetType,
                               const std::vector<uint8_t> &requestPacket,
                               std::vector<uint8_t> &responsePacket,
                               uint8_t nodeId,
                               int retries,
                               uint8_t callbackId,
                               bool waitForCallback,
                               bool waitForResponse,
                               uint8_t cls,
                               uint8_t cmd,
                               uint8_t timeoutSecs) {
  try {
    if (_stopped)
      return;

    responsePacket.clear();

    if (_request.waiting)
      _request.waitingEvent.WaitSeconds(timeoutSecs);

    std::unique_lock<std::mutex> accessGuard(_request.accessMutex);
    _request.packetType = packetType;
    _request.request = requestPacket;
    _request.response.clear();
    _request.resend = false;
    _request.callbackId = callbackId;
    _request.nodeId = nodeId;
    _request.waitForCallback = waitForCallback;
    _request.waitForResponse = waitForResponse;
    _request.cls = cls;
    _request.cmd = cmd;

    _request.waiting = true;

    accessGuard.unlock();

    _request.Unset();

    bool failure = true;

    for (int32_t i = 0; failure && i < retries; ++i) {
      try {
        rawSend(requestPacket);
      }
      catch (const BaseLib::Exception &ex) {
        _out.printError("Error sending packet: " + std::string(ex.what()));
        return;
      }

      bool responseReceived = true;
      if (!_request.event.WaitSeconds(timeoutSecs)) {
        responseReceived = false;
        _out.printError("Error: No response received to packet: " + BaseLib::HelperFunctions::getHexString(requestPacket));
      }

      accessGuard.lock();

      if (_request.resend) {
        _request.resend = false;
        //const uint8_t nrResends = _request.nrResends;
        accessGuard.unlock();

        _request.waitingEvent.SetFlag();
        _request.waitingEvent.NotifyAll();

        std::this_thread::sleep_for(std::chrono::milliseconds(100 /*+ nrResends * 1000*/)); // this is the 100ms from the 6.3 retransmission in Serial API Host Appl. Prg. Guide
        // there is an ambiguity for Twaiting in 6.3 which is cleared in 6.4: "three consecutive frame retransmissions, each with a 1600ms interval. See section 6.1"

        --i;
        continue;
      } else if (responseReceived) {
        responsePacket = _request.response;
        failure = false;
      }

      _request.Clear();
      accessGuard.unlock();

      _request.waiting = false;
      _request.waitingEvent.SetFlag();
      _request.waitingEvent.NotifyAll();

      break; // for resends, see above
    }

    // if signaled above, what was expected (typically callback) was received
    // if expecting a response (not a callback, but a response packet)
    // it will be cleared either by the response or the timeout thread
    // if the callback comes back for the request, it's cleared in the signaling code
    // but if nothing comes back, then it must be cleared somewhere:
    if (failure)
      curSendingPacket.reset();
  }
  catch (const std::exception &ex) {
    _out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
  }
}

template<class Impl>
void Serial<Impl>::processPacket(uint32_t addr, uint8_t epid, std::vector<uint8_t> &data, int offset, uint8_t callbackReply) {
  try {
    if (data.size() >= size_t(offset + 2)) {
      bool trytosend = false;

      const uint8_t cls = data[offset];
      const uint8_t cmd = data[offset + 1];

      // check to see if this is an expected response
      {
        auto curpack = curSendingPacket;

        if (curpack && curpack->expectsResponse) {
          const uint8_t sentCommandClass = curpack->commandClass();
          const uint8_t sentCommandCode = curpack->commandCode();

          const bool isReplyToNonceGet = ZWAVEXml::ZWAVECmdClasses::IsNonceGet(sentCommandClass, sentCommandCode) && 0x80 == cmd;
          const bool isReplyToSchemeInherit = ZWAVEXml::ZWAVECmdClasses::IsSchemeInherit(sentCommandClass, sentCommandCode) && 0x05 == cmd;

          const bool isReplyToNonceGet2 = ZWAVEXml::ZWAVECmdClasses::IsNonceGet2(sentCommandClass, sentCommandCode) && 0x02 == cmd;

          const bool receivedNonceReport = ZWAVEXml::ZWAVECmdClasses::IsNonceReport(cls, cmd);

          if (receivedNonceReport && curpack->IsNonceGetEncap())
            curpack->receivedExpectedNonce = true;

          if ((cls == sentCommandClass && cmd == ZWAVEXml::ZWAVECmdClasses::ExpectedCmdResponse(sentCommandClass, sentCommandCode)) ||
              isReplyToNonceGet || isReplyToNonceGet2 || // nonce get / nonce report is an exception!!!!
              isReplyToSchemeInherit) // scheme inherit expects scheme report back, another exception
          {
            // for version report, only if it's a version response to the requested class
            const bool IsVersionReport = ZWAVEXml::ZWAVECmdClasses::IsVersionCommandReportPacket(cls, cmd);
            if (!IsVersionReport || (IsVersionReport && data.size() >= size_t(offset + 3) && data[offset + 2] == curpack->commandFirstByte())) {
              curpack->receivedExpectedResponse = true;

              if (curpack->hasWaitThread && (!curpack->IsNonceGetEncap() || curpack->receivedExpectedNonce)) {
                waitingThread.NotifyCmdFinished();
                RemoveSentPacket(curpack, true);
              }

              _out.printInfo("Received expected response");

              if (!isReplyToNonceGet && !isReplyToNonceGet2)
                trytosend = true; // if it's a reply to nonce get, it will be tried anyway in HandleSecurityReport below
            }
          } else if (receivedNonceReport && curpack->hasWaitThread && curpack->receivedExpectedResponse && curpack->IsNonceGetEncap()) {
            _out.printInfo("Received expected nonce, the response was already received");

            waitingThread.NotifyCmdFinished();
            RemoveSentPacket(curpack, true);
          }
        }
      }

      const bool securityHandled = Security0.HandleSecurityReport(addr, epid, data, offset);
      const bool securityHandled2 = (securityHandled ? false : Security2.HandleSecurityReport(addr, epid, data, offset));

      if (trytosend)
        tryToSend(addr, IsWakeupDevice(addr)); // only after having the nonce available!

      if (securityHandled || securityHandled2)
        return; // don't send the special security packets up the chain, they are special and already handled
      else
        HighLevel.processPacketHighLevel(addr, epid, data, offset, callbackReply);

      IZWaveInterface::processPacket(addr, epid, data, offset, callbackReply);
    }
  }
  catch (const std::exception &ex) {
    GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
  }
}

template<class Impl>
void Serial<Impl>::HandleAckCanNack(uint8_t code) {
  try {
    // TODO: I receive CAN in a transport session TX, what to do about it?

    if (code == (uint8_t)ZWaveResponseCodes::CAN || code == (uint8_t)ZWaveResponseCodes::NACK) // retry for NACK, too - in 6.3 retransmission in Serial API Host Appl. Prg. Guide is specified to retry for both NACK and CAN
    {
      _out.printInfo("CAN or NACK received, notifying for resend");
      if (_request.NotifyResend()) // will try to resend 3 times
      {
        _out.printInfo("CAN or NACK received, notified resend");
        auto curpack = curSendingPacket;
        if (curpack && curpack->hasWaitThread) {
          _out.printInfo("CAN or NACK received, current packet has a wait thread");

          uint8_t nodeID = uint8_t(curpack->destinationAddress());
          bool serviceExists = false;
          {
            std::lock_guard<std::mutex> lock(_servicesMutex);
            if (services.find(nodeID) != services.end())
              serviceExists = true;
          }

          if (serviceExists)
            waitingThread.RestartWaitThread(nodeID, 3); // TODO: what if it's a response to a 'nonce report' sent? In that case 5 sec might be needed
        } else
          _out.printInfo("CAN or NACK received, there is no current packet or it has no wait thread");
      } else {
        _out.printInfo("CAN or NACK received, cannot retry");
        ReceivedResponse(false);
      }

    }
      //else if(code == (uint8_t)ZWaveResponseCodes::NACK)
      //    ReceivedResponse(false);
    else if (code != (uint8_t)ZWaveResponseCodes::ACK)
      _out.printError("Error: Unknown response code: " + BaseLib::HelperFunctions::getHexString(code));

    //ReceivedResponse(code == (uint8_t)ZWaveResponseCodes::ACK);
  }
  catch (const std::exception &ex) {
    GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
  }
}

template<class Impl>
void Serial<Impl>::TXTransportSessionCompleted() {
  //ReceivedResponse(true, false);
}

template<class Impl>
void Serial<Impl>::RXTransportSessionCompleted() {

}

template<class Impl>
void Serial<Impl>::processRawPacket(std::vector<uint8_t> &data) {
  try {
    if (_bl->debugLevel >= 5) {
      if (data.size() > 1) {
        if (data.size() >= 2) {
          auto functionIterator = _zWaveFunctionIds.find(function(data));
          _out.printInfo("Debug: Received packet " + BaseLib::HelperFunctions::getHexString(data) + "; Direction: " + (data.at(2) == uint8_t(ZWaveDirection::ANS) ? "Response" : "Request") + "; Function: "
                             + (functionIterator == _zWaveFunctionIds.end() ? "UNKNOWN" : functionIterator->second));
        } else
          _out.printInfo("Debug: Received packet " + BaseLib::HelperFunctions::getHexString(data));
      } else if (data.size() == 1) {
        if (data.at(0) == (uint8_t)ZWaveResponseCodes::ACK)
          _out.printInfo("Debug: Received ACK");
        else if (data.at(0) == (uint8_t)ZWaveResponseCodes::NACK)
          _out.printInfo("Debug: Received NACK");
        else if (data.at(0) == (uint8_t)ZWaveResponseCodes::CAN)
          _out.printInfo("Debug: Received CAN");
      }
    }

    if (1 == data.size()) {
      const uint16_t packetType = data.at(0);
      _request.NotifyIfExpectedAndNotWait(packetType, data);

      HandleAckCanNack(data.at(0));

      return;
    } else if (data.size() > 2) {
      const uint16_t packetType = (data.at(2) << 8) | function(data);
      _request.NotifyIfExpectedAndNotWait(packetType, data);
    } else if (data.size() == 2)
      _out.printInfo("Debug: Unexpected packet of size 2 received: " + BaseLib::HelperFunctions::getHexString(data));

    if (data.size() <= 3)
      return;

    if (CmdFunction(data)) {
      uint8_t callbackReply = data[data.size() - 2];

      int pos = CommandIndex(data);

      int packetSize = (int)data.size() - 2;
      if (pos >= packetSize) // not a command packet, seems to be some sort of acknowledge packet
      {
        callbackReply = GetNodeID(data);
        const uint16_t packetType = (data.at(2) << 8) | function(data);

        if (pos == packetSize + 1) {
          _out.printInfo("Empty packet, seems to be an ACK from node/callback ID: " + BaseLib::HelperFunctions::getHexString(callbackReply));

          std::unique_lock<std::mutex> accessGuard(_request.accessMutex);
          if (_request.packetType != 0 && _request.packetType == packetType && _request.waitForCallback && (callbackReply == _request.nodeId || callbackReply == _request.callbackId)) {
            // 0x00 - ok, 0x01 - no ack = retransmission error, 0x02 - fail, 0x03 - not idle, 0x04 no route
            // must deal with them properly, for now simply fail if not ack

            const uint8_t errorCode = GetRejectionCode(data);
            if (0 == errorCode) {
              _request.response = data;
              _request.resend = false;
              accessGuard.unlock();

              //_request.Notify(); // not needed, it will be set by ReceivedResponse

              _out.printInfo("Sent packet acknowledged from node/callback ID: " + BaseLib::HelperFunctions::getHexString(callbackReply));

              ReceivedResponse(true);
            } else // for 'not idle' try again?
            {
              accessGuard.unlock();

              _out.printInfo("Sent packet acknowledged from node/callback ID: " + BaseLib::HelperFunctions::getHexString(callbackReply) + " but it was a rejection with code: " + std::to_string(int(errorCode)));

              ReceivedResponse(false);
            }
          }
        } else {
          _out.printInfo("Empty packet, seems to be a response from controller with code: " + BaseLib::HelperFunctions::getHexString(callbackReply));

          // must look more into this

          // TODO: check to see if I can make this work for transport, avoiding callback confirmation could speed things up a little
          auto curPack = curSendingPacket;

          if (HighLevel.transportSessionsTX->IsActive() || (curPack && curPack->transportSession)) // now checks for transport, apparently no callback is sent back for transport
            ReceivedSomeResponse();
          else if (callbackReply != 0x1)
            ReceivedResponse(false, false);
          //else
          //    ReceivedResponse(true); // EXPERIMENTAL: sent through routing???? I don't know exactly what the packet means... but for some reason it seems to help for transport packets with callback 0

          // the packet seems to go through even if the above code is uncommented and a callback ack is not returned back
        }

        return;
      } else if (data.size() > 2) {
        const uint8_t nodeId = GetNodeID(data);
        // might be a reply with the callback id

        // accept any kind of response that packs a cmd
        const uint16_t packetType1 = (data.at(2) << 8) | (uint8_t)ZWaveFunctionIds::ZW_SEND_DATA;
        const uint16_t packetType2 = (data.at(2) << 8) | (uint8_t)ZWaveFunctionIds::APPLICATION_COMMAND_HANDLER;
        const uint16_t packetType3 = (data.at(2) << 8) | (uint8_t)ZWaveFunctionIds::ZW_APPLICATION_COMMAND_HANLDER_BRIDGE;

        std::unique_lock<std::mutex> accessGuard(_request.accessMutex);
        if (_request.packetType != 0 && (_request.packetType == packetType1 || _request.packetType == packetType2 || _request.packetType == packetType3)) {
          if (_request.waitForCallback && (callbackReply == _request.callbackId || (_request.callbackId == nodeId && GetRejectionCode(data) == 0))) {
            _request.response = data;
            _request.resend = false;
            accessGuard.unlock();

            //_request.Notify(); // not needed, it will be set by ReceivedResponse

            _out.printInfo("Sent packet acknowledged with callback: " + (callbackReply == _request.callbackId ? BaseLib::HelperFunctions::getHexString(callbackReply) : BaseLib::HelperFunctions::getHexString(nodeId)));

            ReceivedResponse(true);
          } else if (_request.waitForResponse && (callbackReply == _request.callbackId || _request.nodeId == nodeId) && data.size() > size_t(pos + 1) && data[pos] == _request.cls && (data[pos + 1] == _request.cmd || 0xff == _request.cmd)) {
            // this is a special case, this is needed in case of the network key set/verify
            if (ZWAVEXml::ZWAVECmdClasses::IsNonceReport(data[pos], data[pos + 1])) {
              _out.printInfo("Special case, received expected nonce");
              processPacket(nodeId, 0, data, pos, callbackReply);
            } else if (ZWAVEXml::ZWAVECmdClasses::IsNonceReport2(data[pos], data[pos + 1])) // handled differently but better safe than sorry
            {
              _out.printInfo("Special case, received expected Security 2 nonce");
              processPacket(nodeId, 0, data, pos, callbackReply);
            }

            // avoid notifying for an already received packet

            // TODO: should I also check for special packets that have a seqno inside (like S2) and see if that one is not duplicated?

            bool alreadyNotified = false;
            if (callbackReply && function(data) != (uint8_t)ZWaveFunctionIds::APPLICATION_COMMAND_HANDLER) {
              accessGuard.unlock();
              {
                std::lock_guard<std::mutex> lock(lastResponseCallbackMutex);

                if (lastResponseCallback.find(nodeId) != lastResponseCallback.end()) {
                  if (lastResponseCallback[nodeId] == callbackReply)
                    alreadyNotified = true;
                }

                lastResponseCallback[nodeId] = callbackReply;
              }

              accessGuard.lock();
            }

            _out.printInfo("Sent packet replied with callback: " + BaseLib::HelperFunctions::getHexString(callbackReply));

            if (!alreadyNotified) {
              _request.response = data;
              _request.resend = false;
              accessGuard.unlock();
              //_request.Notify(); // not needed, it will be set by ReceivedResponse

              ReceivedResponse(true);
            } else {
              accessGuard.unlock();

              _out.printInfo("Sent packet replied with a callback that seems to be a duplicate: " + BaseLib::HelperFunctions::getHexString(callbackReply));
            }

            // except nonce report
            return;
          } else if (_request.waitForCallback && (_request.callbackId == nodeId && GetRejectionCode(data) != 0)) {
            accessGuard.unlock();

            _out.printInfo("Sent packet acknowledged with callback: " + BaseLib::HelperFunctions::getHexString(nodeId) + " but it is a rejection");

            ReceivedResponse(false);

            return;
          }
        }
      }

      int savePos = pos;

      uint8_t nodeID = GetNodeID(data);

      if (function(data) == (uint8_t)ZWaveFunctionIds::APPLICATION_COMMAND_HANDLER /*|| function(data) == (uint8_t)ZWaveFunctionIds::ZW_APPLICATION_COMMAND_HANLDER_BRIDGE*/)
        callbackReply = 0;

      // avoid notifying for an already received packet
      if (callbackReply) {
        std::lock_guard<std::mutex> lock(lastResponseCallbackMutex);
        lastResponseCallback[nodeID] = callbackReply;
      }

      Serial::RemoveCrcAndCallback(data);

      const uint8_t cls = data[pos];
      const uint8_t cmdcode = data[pos + 1];

      if (cls == 0x60 && cmdcode == 0x0D)
        pos += 4; // multi channel
      else if (cls == 0x60 && cmdcode == 0x06)
        pos += 3; // multi instance

      if (GD::family && GD::family->_commandClasses) {
        if (ZWAVEXml::ZWAVECmdClasses::IsTransportClass(cls)) {

          if (HighLevel.ReceiveAndHandleTransportSessionPacket(nodeID, data, pos))
            return;

          // will be passed to be processed further (as received packet) only if the above returns false
        } else if (ZWAVEXml::ZWAVECmdClasses::IsNonceGet(cls, cmdcode)) {
          Security0.HandleNonceGet(nodeID, callbackReply);
          return;
        } else if (ZWAVEXml::ZWAVECmdClasses::IsNonceGet2(cls, cmdcode)) {
          ZWAVECommands::Security2NonceGet cmd;
          if (cmd.Decode(data, pos))
            Security2.HandleNonceGet(nodeID, callbackReply, cmd.seqNum);
          else
            _out.printDebug("Could not decode Security 2 nonce get command");

          return;
        } else if (ZWAVEXml::ZWAVECmdClasses::IsSecurityEncapsulation(cls, cmdcode)) // security class, either security encapsulation or security encap nonce get
        {
          _out.printInfo(std::string("Received security ") + std::string(cmdcode == 0x81 ? "encapsulation" : "nonce get encapsulation") + " packet, trying to decode...");

          bool sequenced = false;
          bool firstInSequence = true;
          uint8_t sequenceId = 0;

          std::vector<uint8_t> out = Security0.DecodeAndHandleSecureEncapsulateReceived(nodeID, callbackReply, cls, cmdcode, data, pos, sequenced, firstInSequence, sequenceId);

          data.resize(out.size() > 0 ? out.size() - 1 : 0);
          if (out.size() > 1)
            std::copy(out.begin() + 1, out.end(), data.begin());
          savePos = 0;

          if (sequenced)
            Security0.HandleSequencedSecurityEncap(nodeID, data, sequenced, firstInSequence, sequenceId);

          if (data.size() >= 2 && (!sequenced || !firstInSequence) && AvoidDuplicates(data[0], data[1]) && isAlreadyReceived(nodeID, data)) {
            _out.printDebug(
                "Duplicate received from node id: " + std::to_string(nodeID) + " for command class: 0x" + BaseLib::HelperFunctions::getHexString(data[0]) + " and command: 0x" + BaseLib::HelperFunctions::getHexString(data[1]) + ". Ignoring");

            // check for a bug
            //static int cnt = 0;
            //if (++cnt > 5) exit(1);

            return;
          }

          setLastPacketReceived(nodeID, data); // for the decoded packets from secure packets, too
        } else if (ZWAVEXml::ZWAVECmdClasses::IsSecurity2Encapsulation(cls, cmdcode)) // security class, either security encapsulation or security encap nonce get
        {
          _out.printInfo("Received security S2 encapsulation packet, trying to decode...");

          data = Security2.DecodeAndHandleSecureEncapsulateReceived(nodeID, callbackReply, cls, cmdcode, data, pos);
          savePos = 0;

          if (data.size() >= 2 && AvoidDuplicates(data[0], data[1]) && isAlreadyReceived(nodeID, data)) {
            _out.printDebug(
                "Duplicate received from node id: " + std::to_string(nodeID) + " for command class: 0x" + BaseLib::HelperFunctions::getHexString(data[0]) + " and command: 0x" + BaseLib::HelperFunctions::getHexString(data[1]) + ". Ignoring");

            // check for a bug
            //static int cnt = 0;
            //if (++cnt > 5) exit(1);

            return;
          }

          setLastPacketReceived(nodeID, data); // for the decoded packets from secure packets, too
        } else {
          // ignore it if it's already handled and it's a version report
          if (AvoidDuplicates(cls, cmdcode) && isAlreadyReceived(nodeID, data)) {
            _out.printDebug("Duplicate received from node id: " + std::to_string(nodeID) + " for command class: 0x" + BaseLib::HelperFunctions::getHexString(cls) + " and command: 0x" + BaseLib::HelperFunctions::getHexString(cmdcode) + ". Ignoring");
            return;
          }

          setLastPacketReceived(nodeID, data); // for not secure packets, too
        }
      }

      if (data.size() > 0)
        processPacket(nodeID, 0, data, savePos, callbackReply);
    } else
      HandleSpecialFunction(data);
  }
  catch (const std::exception &ex) {
    _out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
  }
}

template<class Impl>
bool Serial<Impl>::HandleSpecialFunction(const std::vector<uint8_t> &data) {
  try {
    // handle some functions
    switch ((ZWaveFunctionIds)function(data)) {
      case ZWaveFunctionIds::ZW_APPLICATION_UPDATE: {
        if (data.size() > 11) {
          const uint8_t nodeId = GetNodeID(data);
          int len = data[6];
          len -= 3;
          int packlen = data.size() - 10;
          if (packlen < len)
            len = packlen;

          _out.printInfo("ZW_APPLICATION_UPDATE, code: 0x" + BaseLib::HelperFunctions::getHexString(data[4]));

          if (0x84 == data[4]) // node info received
          {
            if (!_initComplete) {
              infoReadyEvent.SetFlag();
            }
            infoReadyEvent.NotifyAll();

            bool needsManufacturerInfo = false;
            bool supportsSecurity = false;
            bool supportsSecurity2 = false;
            bool isWakeup = false;
            bool hasSecureClassesAlready = false;

            if (nodeId > 0) {
              std::lock_guard<std::mutex> lock(_servicesMutex);
              ZWAVEService &service = services[nodeId];

              bool match = true;
              //bool hasSecure = false;
              for (int i = 0; i < len; ++i) {
                const uint8_t cls = data[10 + i];
                if (cls != 0x98 && !service.SupportsCommandClassNonSecure(cls)) {
                  match = false;
                  break;
                }
                /*
                else if (0x98 == cls)
                {
                    hasSecure = true;
                }
                */
              }

              if (!match) {
                service.info.resize(2 + len);
                // check the previous 3 bytes to see if they match the info from service? Also basicDeviceClass?
                std::copy(data.begin() + 10, data.begin() + 10 + len, service.info.begin() + 2);

                service.AddMandatoryClasses();
              }

              needsManufacturerInfo = !service.IsValid() || !service.isAdded;

              supportsSecurity = (service.SupportsSecurity() /*|| hasSecure*/) && (!service.attemptedAskingForSecurity || service.tryIncludeSecurely)/*&& service.isSecured*/;
              supportsSecurity2 = (service.SupportsSecurity2() /*|| hasSecure*/) && (!service.attemptedAskingForSecurity || service.tryIncludeSecurely)/*&& service.isSecured*/;
              hasSecureClassesAlready = !service.secureClasses.empty();

              if (supportsSecurity || supportsSecurity2) {
                service.RemoveSecurityClassFromNonSecure();
                service.tryIncludeSecurely = false;
                // tryIncludeSecurely is set in network admin, the S2 level should be already set from there
                if (!service.attemptedAskingForSecurity && !service.tryIncludeSecurely && supportsSecurity2 && 0 == service.security2Level)
                  service.security2Level = 3; // start with level 3 and go down from there
                service.attemptedAskingForSecurity = true;
              }

              isWakeup = service.IsWakeupDevice();

              _out.printInfo("Service info: " + BaseLib::HelperFunctions::getHexString(service.info) + " for Node: " + BaseLib::HelperFunctions::getHexString(nodeId));

              if (service.SupportsSecurity2())
                _out.printInfo("Node: 0x" + BaseLib::HelperFunctions::getHexString(nodeId) + " supports S2 security!!!");

              // TODO: there are various problems with this when the database is deleted

              // if a securely encapsulated S2 packet is received from the node, mark it immediately as S2 (isSecured2 = true) - done!
              // if a securely encapsulated S0 packet is received from the node, mark it immediately as regularly secure (isSecured = true) - done!

              // avoid querying S2 if it's S0, or S0 if it's S2
              // important: see if this change does not affect some other things!!!!!!!!!!!!!!!!

              // another issue is when a S2 packet comes, a nonce report will be sent back, because it cannot be decrypted
              // that's ok, but which key is to be used? Start with the highest level and go down until it succeeds
              // possibly put a counter in the SPAN entry, incremented each time decryption fails and reset to zero if it succeeds
              // for a certain count of failures, reset it and set the 'level' for S2 down

              if (supportsSecurity && !hasSecureClassesAlready)
                _out.printInfo("Supports security S0, security classes should be retrieved!");
              if (supportsSecurity2 && !hasSecureClassesAlready)
                _out.printInfo("Supports security S2, security classes should be retrieved!");

              if ((supportsSecurity || supportsSecurity2) && !hasSecureClassesAlready && !psk.empty())
                service.nrSecureReports = 0;
            }

            if (supportsSecurity2 && !hasSecureClassesAlready && !psk.empty()) {
              ZWAVECommands::Security2CommandsSupportedGet securityGetCmd;

              std::vector<uint8_t> pdata = securityGetCmd.GetEncoded();
              PZWavePacket packet = std::make_shared<ZWavePacket>(pdata);
              packet->setDestinationAddress(nodeId);
              packet->expectsResponse = true;
              enqueuePacket(packet, isWakeup, true);
            }

            if (supportsSecurity && !hasSecureClassesAlready && !psk.empty()) {
              ZWAVECommands::SecurityCommandsSupportedGet securityGetCmd;

              std::vector<uint8_t> pdata = securityGetCmd.GetEncoded();
              PZWavePacket packet = std::make_shared<ZWavePacket>(pdata);
              packet->setDestinationAddress(nodeId);
              packet->expectsResponse = true;
              enqueuePacket(packet, isWakeup, true);
            }

            // after this just send a ManufacturerSpecificGet to the node and when receiving the report the service should be ready - just update it

            if (needsManufacturerInfo) {
              ZWAVECommands::ManufacturerSpecificGet cmd;
              std::vector<uint8_t> pdata = cmd.GetEncoded();

              PZWavePacket packet = std::make_shared<ZWavePacket>(pdata);
              packet->setDestinationAddress(nodeId);
              packet->expectsResponse = true;
              enqueuePacket(packet, isWakeup);
            }

            tryToSend(nodeId, isWakeup);

          } // some more codes: 0x10 - succ id, 0x20 - delete done, 0x40 - add done, 0x81 - request node info failed, 0x82 request info done
          else if (0x40 == data[4]) // add done
          {
            if (nodeId > 0) {
              bool isWakeup = false;
              bool supportsWakeup = false;
              bool hasAssociations = false;
              bool supportsSecurity = false;
              bool supportsSecurity2 = false;
              bool supportsMulti = false;
              bool supportsMultiAssoc = false;
              bool tryAddSecurely = false;
              bool askManufacturer = false;
              int securityLevel = 0;
              {
                std::lock_guard<std::mutex> lock(_servicesMutex);
                ZWAVEService &service = services[nodeId];

                service.info.resize(2 + len);
                // check the previous 3 bytes to see if they match the info from service? Also basicDeviceClass?
                std::copy(data.begin() + 10, data.begin() + 10 + len, service.info.begin() + 2);

                service.AddMandatoryClasses();

                _out.printInfo("Service info: " + BaseLib::HelperFunctions::getHexString(service.info) + " for NEW Node: 0x" + BaseLib::HelperFunctions::getHexString(nodeId));

                if (service.SupportsSecurity2()) {
                  supportsSecurity2 = true;
                  _out.printInfo("Node: 0x" + BaseLib::HelperFunctions::getHexString(nodeId) + " supports S2 security!!!");
                }

                service.nodeid = nodeId;
                service.addr.sin_addr.s_addr = nodeId;
                service.addr.sin_port = 0;
                service.isValidAddress = true;

                service.name = service.host_name = std::string("SE") + BaseLib::HelperFunctions::getHexString(_homeId) + "00" + BaseLib::HelperFunctions::getHexString(nodeId, 2);

                isWakeup = service.IsWakeupDevice();
                supportsWakeup = service.SupportsWakeupClass();
                hasAssociations = service.SupportsAssociation();
                supportsSecurity = service.SupportsSecurity();
                supportsMulti = service.SupportsMulti();
                supportsMultiAssoc = service.SupportsMultiAssociation();
                tryAddSecurely = service.tryIncludeSecurely;

                if (supportsSecurity || supportsSecurity2) {
                  service.tryIncludeSecurely = false; // don't try again

                  // add done when adding a node, this needs more than this:

                  //if (!service.attemptedAskingForSecurity && !service.tryIncludeSecurely && supportsSecurity2 && 0 == service.security2Level)
                  //    service.security2Level = 3; // start with level 3 and go down from there

                  // see below, KEX did not happen yet, that one will set the security level

                  service.attemptedAskingForSecurity = true;
                  service.RemoveSecurityClassFromNonSecure();
                }

                //service.attemptedAskingForSecurity = true;

                askManufacturer = service.manufacturerID == 0 && service.productType == 0 && service.productID == 0;

                if (tryAddSecurely && (supportsSecurity || supportsSecurity2) && !psk.empty())
                  service.nrSecureReports = 0;
              }

              const uint8_t nodeIdBin = nodeId - 1;
              const uint8_t byte = nodeIdBin >> 3;
              const uint8_t bit = 1 << (nodeIdBin & 0x7);
              _nodesList[byte] |= bit;

              if (tryAddSecurely) {
                if (supportsSecurity2 && networkAdmin.S2mode) {
                  // TODO: check this!
                  // just for tests now
                  //std::vector<uint8_t> dskTest({ 0xA1, 0x07 }); // this is for the test device

                  networkAdmin.StartNetworkAdmin();
                  supportsSecurity2 = Security2.SecurityKeyExchange(nodeId, isWakeup, false, networkAdmin.MaxLevelGranted, /*dskTest*/networkAdmin.dskStart, securityLevel, networkAdmin.GrantOnlyMaxLevel);
                  networkAdmin.EndNetworkAdmin(false);

                  if (supportsSecurity2) {
                    supportsSecurity = false;
                    std::lock_guard<std::mutex> lock(_servicesMutex);
                    networkAdmin.MaxLevelGranted = services[nodeId].security2Level = securityLevel;
                    services[nodeId].isSecured2 = true;
                  }
                } else if (supportsSecurity) {
                  supportsSecurity = Security0.SecurityKeySet(nodeId, isWakeup);
                }
              }

              HighLevel.SendConfigPackets(tryAddSecurely && supportsSecurity, tryAddSecurely && supportsSecurity2, securityLevel, nodeId, isWakeup, supportsWakeup, hasAssociations, supportsMulti, supportsMultiAssoc, askManufacturer);
            }
          } else if (0x20 == data[4]) // delete done
          {
            RemoveNodeFromServices(nodeId);
          } else if (0x81 == data[4]) // request info failed, try again
          {
            if (++retryno <= 3) {
              _out.printInfo("Request info failed, trying again...");
              RequestNodeInfo(infoNode);
            }
          } else if (0x82 == data[4]) {
            _out.printInfo("Request info succeeded");
          }
        }
      }
        return true;

      case ZWaveFunctionIds::ZW_GET_VIRTUAL_NODES:
        if (data.size() < 29 + 5) {
          _out.printError("Error in ZWAVE_GET_VIRTUAL_NODES: " + BaseLib::HelperFunctions::getHexString(data));
          return false;
        }
        std::copy(data.begin() + 4, data.begin() + 4 + 29, _virtualNodes.begin());
        return true;

      case ZWaveFunctionIds::SERIAL_API_GET_INIT_DATA:
        if (data.size() < 29 + 7 || 29 != data.at(6)) {
          _out.printError("Error in SERIAL_API_GET_INIT_DATA: " + BaseLib::HelperFunctions::getHexString(data));
          return false;
        }

        std::copy(data.begin() + 7, data.begin() + 7 + 29, _nodesList.begin());

        if (networkAdmin._networkManagement) {
          std::unique_lock<std::mutex> lock(_servicesMutex);
          for (int byte = 0; byte < 29; ++byte) {
            for (int bit = 0; bit < 8; ++bit) {
              uint8_t nodeID = 8 * byte + bit + 1;
              if (!(_nodesList.at(byte) & (0x01 << bit))) {
                auto it = services.find(nodeID);
                if (it != services.end()) {
                  if (GD::family)
                    GD::family->deletePeer(&it->second);
                  services.erase(it);
                  lock.unlock();
                  queues.RemoveQueueFor(nodeID);
                  queues.ResetSecureCount(nodeID);
                  lock.lock();

                  for (uint16_t epid = 1; epid <= 0xEF; ++epid) {
                    const uint16_t id = GetFakeAddress(nodeID, epid);

                    auto epit = services.find(id);
                    if (epit != services.end()) {
                      if (GD::family)
                        GD::family->deletePeer(&epit->second);
                      services.erase(epit);
                    }
                  }
                }
              }
            }
          }
        }

        return true;

      case ZWaveFunctionIds::ZW_REQUEST_NODE_INFO: // Apparently we should not receive this, the stick will handle it and reply without passing it further
        // probably here I should send a packet with all supported classes
        if (data.size() > 5) {
          uint8_t nodeId = GetNodeID(data);

          if (data.at(2) == uint8_t(ZWaveDirection::REQ)) {
            _out.printInfo("Received request node info, trying to reply");

            if (1 == nodeId) {
              std::vector<uint8_t> responseData(31);

              responseData[0] = (uint8_t)ZWaveResponseCodes::SOF;
              responseData[1] = 28; // length of frame
              responseData[2] = uint8_t(ZWaveDirection::ANS); // response
              responseData[3] = (uint8_t)ZWaveFunctionIds::ZW_APPLICATION_UPDATE; // func send data
              responseData[4] = 0x84; // UPDATE_STATE_SUC_ID???, UPDATE_STATE_NODE_INFO_SMARTSTART_HOMEID_RECEIVED: 0x85, UPDATE_STATE_INCLUDED_NODE_INFO_RECEIVED 0x86
              responseData[5] = 1; // node id
              responseData[6] = 19; // length
              responseData[7] = 0x02; // static controller
              responseData[8] = 0x01; // generic type generic controller

              responseData[9] = 16; // length

              // supported classes
              //responseData[10] = 0x5E; // ZWave+
              responseData[10] = 0x55; // transport
              responseData[11] = 0x6C; // supervision
              responseData[12] = 0x98; // security, of course
              responseData[13] = 0x9F; // S2 security
              responseData[14] = 0x86; // command class version
              responseData[15] = 0x8F; // multi cmd packing
              responseData[16] = 0x56; // crc16 encapsulation
              responseData[17] = 0x8A; // time

              responseData[18] = 0xEF; // marker, after this controlled classes follow
              responseData[19] = 0x34; // network management inclusion

              responseData[20] = 0x84; // wakeup
              responseData[21] = 0x70; // configuration
              responseData[22] = 0x60; // multi channel
              responseData[23] = 0x72; // manufacturer
              responseData[24] = 0x85; // association
              responseData[25] = 0x8E; // multi channel association
              responseData[26] = 0x80; // battery

              // to add more!!!!!

              responseData[27] = uint8_t(ZWaveTransmitOptions::TransmitACK) | uint8_t(ZWaveTransmitOptions::TransmitAutoRoute) | uint8_t(ZWaveTransmitOptions::TransmitExplore);
              responseData[28] = data[5]; // callback id
              addCrc8(responseData);

              rawSend(responseData);

              return true;
            } else {
              _out.printInfo("Node info request received for node " + BaseLib::HelperFunctions::getHexString(nodeId) + ", not handled yet");
            }
          } else {
            _out.printInfo("Node info response received for node " + BaseLib::HelperFunctions::getHexString(nodeId));
          }
        }
        break;

      case ZWaveFunctionIds::ZW_ADD_NODE_TO_NETWORK:return networkAdmin.HandleNodeAddFunction(data);

      case ZWaveFunctionIds::ZW_REMOVE_NODE_FROM_NETWORK:return networkAdmin.HandleNodeRemoveFunction(data);

      case ZWaveFunctionIds::ZW_REMOVE_FAILED_NODE_ID:return networkAdmin.HandleFailedNodeRemoveFunction(data);

      case ZWaveFunctionIds::ZW_REPLACE_FAILED_NODE:return networkAdmin.HandleFailedNodeReplaceFunction(data);

#ifdef NETORW_UPDATE
        case ZWaveFunctionIds::ZW_REQUEST_NETWORK_UPDATE:
            return networkAdmin.HandleNetworkUpdateFunction(data);
#endif

#ifdef ZWAVE_LEARN
        case ZWaveFunctionIds::ZW_SET_LEARN_MODE:
            return networkAdmin.HandleLearnModeFunction(data);

#endif // ZWAVE_LEARN

      case ZWaveFunctionIds::ZW_IS_FAILED_NODE:return networkAdmin.HandleIsFailedNodeFunction(data);

      case ZWaveFunctionIds::GET_ROUTING_TABLE_LINE:return networkAdmin.HandleNeighborListFunction(data);

      case ZWaveFunctionIds::ZW_REQUEST_NODE_NEIGHBOR_UPDATE:return networkAdmin.HandleNeighborUpdateFunction(data);

      case ZWaveFunctionIds::ZW_ASSIGN_RETURN_ROUTE:return networkAdmin.HandleReturnRouteAddFunction(data);

      case ZWaveFunctionIds::ZW_DELETE_RETURN_ROUTE:return networkAdmin.HandleReturnRouteDelFunction(data);

      case ZWaveFunctionIds::ZW_ASSIGN_SUC_RETURN_ROUTE:return networkAdmin.HandleSUCRouteAddFunction(data);

      case ZWaveFunctionIds::ZW_DELETE_SUC_RETURN_ROUTE:return networkAdmin.HandleSUCRouteDelFunction(data);

      case ZWaveFunctionIds::ZW_REDISCOVERY_NEEDED:return networkAdmin.HandleRediscoveryNeededFunction(data);
        /*
            case ZWaveFunctionIds::FUNC_ID_NVM_BACKUP_RESTORE:
                return networkAdmin.HandleBackupFunction(data);
        */
      case ZWaveFunctionIds::ZW_GET_NODE_PROTOCOL_INFO:return false; // handled elsewhere
      default:
        if (_initComplete) {
          if (data.size() > 2) {
            auto functionIterator = _zWaveFunctionIds.find(function(data));
            _out.printError("Function not handled: " + BaseLib::HelperFunctions::getHexString(data) + "; Direction: " + (data.at(2) == uint8_t(ZWaveDirection::ANS) ? "Response" : "Request") + "; Function: "
                                + (functionIterator == _zWaveFunctionIds.end() ? "UNKNOWN" : functionIterator->second));
          } else
            _out.printError("Function not handled: " + BaseLib::HelperFunctions::getHexString(data));
        }

        break;
    }
  }
  catch (const std::exception &ex) {
    GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
  }

  return false;
}

template<class Impl>
void Serial<Impl>::RemoveNodeFromServices(uint8_t nodeId) {
  try {
    if (!networkAdmin._networkManagement || 0xff == nodeId || 0x01 >= nodeId) {
      _out.printInfo("Trying to remove node " + std::to_string(int(nodeId)) + " from services, but network management is turned off or the node is invalid");
      return;
    } else
      _out.printInfo("Remove node " + std::to_string(int(nodeId)) + " from services");

    queues.RemoveQueueFor(nodeId);
    queues.ResetSecureCount(nodeId);

    transportSessionsRX->RemoveSession(nodeId);
    HighLevel.transportSessionsTX->RemoveSession(nodeId);

    _out.printInfo("After remove queue, locking services...");

    std::lock_guard<std::mutex> lock(_servicesMutex);

    _out.printInfo("Services locked!");

    auto it = services.find(nodeId);
    if (it != services.end()) {
      const bool hasEndpoints = it->second.SupportsMulti();

      if (GD::family)
        GD::family->deletePeer(&it->second);
      services.erase(it);

      _out.printInfo("Deleted node " + std::to_string(int(nodeId)) + " from services");

      if (hasEndpoints) // although this enumerates all possible end points, it should not take long and it's safer that way, to ensure all of them are removed
      {
        _out.printInfo("The deleted node " + std::to_string(int(nodeId)) + " has endpoints, deleting them as well");

        for (uint16_t epid = 1; epid <= 0xEF; ++epid) {
          const uint16_t id = GetFakeAddress(nodeId, epid);

          auto epit = services.find(id);
          if (epit != services.end()) {
            if (GD::family)
              GD::family->deletePeer(&epit->second);
            services.erase(epit);
          }
        }
      }
    }

    // remove it from _nodesList as well
    --nodeId;
    uint8_t byte = nodeId >> 3;
    uint8_t bit = 1 << (nodeId & 0x7);
    _nodesList[byte] &= ~bit;
  }
  catch (const std::exception &ex) {
    GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
  }
}

template<class Impl>
std::vector<uint8_t> Serial<Impl>::PackCmdPacket(uint8_t nodeId, uint8_t callbackid, const std::vector<uint8_t> &packet, uint8_t options) {
  std::vector<uint8_t> realPacket(9 + packet.size());

  realPacket[0] = (uint8_t)ZWaveResponseCodes::SOF;

  realPacket[1] = 7 + packet.size(); // length of frame

  realPacket[2] = uint8_t(ZWaveDirection::REQ); // request
  realPacket[3] = (uint8_t)ZWaveFunctionIds::ZW_SEND_DATA; // func send data
  realPacket[4] = nodeId; // node id
  realPacket[5] = packet.size(); // payload length

  std::copy(packet.begin(), packet.end(), realPacket.begin() + 6);

  realPacket[6 + packet.size()] = options;
  realPacket[7 + packet.size()] = callbackid;

  addCrc8(realPacket);

  return realPacket;
}

// used only at initialization (and perhaps in network admin if needed)
template<class Impl>
bool Serial<Impl>::rawSendWaitAck(const std::vector<uint8_t> &packet, uint8_t nodeId) {
  try {
    std::vector<uint8_t> response(1);

    getResponse((uint8_t)ZWaveResponseCodes::ACK, packet, response, nodeId);
    if (response.size() != 1 || response.at(0) != (uint8_t)ZWaveResponseCodes::ACK)
      return false;

    return true;
  }
  catch (const std::exception &ex) {
    GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
  }

  return false;
}

// used only in sendCmdPacketWaitResponse
template<class Impl>
bool Serial<Impl>::rawSendWaitResponse(const std::vector<uint8_t> &packet, uint8_t nodeId, uint8_t callbackId, uint8_t cls, uint8_t cmd, std::vector<uint8_t> &response, unsigned int seconds) {
  try {
    getResponse(0x0013, packet, response, nodeId, 5, callbackId, false, true, cls, cmd, seconds);

    return true;
  }
  catch (const std::exception &ex) {
    GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
  }

  return false;
}

// this is used only for security negotiation, does not set cur sending packet
template<class Impl>
bool Serial<Impl>::sendCmdPacketWaitResponse(uint8_t nodeId, uint8_t callbackid, std::vector<uint8_t> &packet, uint8_t cls, uint8_t cmd, std::vector<uint8_t> &response, unsigned int seconds, uint8_t options) {
  try {
    std::vector<uint8_t> realPacket = PackCmdPacket(nodeId, callbackid, packet, options);

    return rawSendWaitResponse(realPacket, nodeId, callbackid, cls, cmd, response, seconds);
  }
  catch (const std::exception &ex) {
    GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
  }

  return false;
}

// used from sendCmdPacket and PingNode, but the later is not used currently
template<class Impl>
bool Serial<Impl>::rawSendWaitCallback(const std::vector<uint8_t> &packet, uint8_t nodeId, uint8_t callbackId) {
  std::vector<uint8_t> response;

  getResponse(0x0013, packet, response, nodeId, 1, callbackId, true);

  return true;
}

// used by security, but does not set the cur sending packet - for example for sending nonces (here also setting the cur sending packet, so it depends)
// and also used by tryToSend - so most packets go through it
template<class Impl>
bool Serial<Impl>::sendCmdPacket(uint8_t nodeId, uint8_t callbackid, std::vector<uint8_t> &packet, uint8_t options) {
  try {
    std::vector<uint8_t> realPacket = PackCmdPacket(nodeId, callbackid, packet, options);

    return rawSendWaitCallback(realPacket, nodeId, callbackid);
  }
  catch (const std::exception &ex) {
    GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
  }

  return false;
}

template<class Impl>
bool Serial<Impl>::PingNode(uint8_t nodeId) {
  std::vector<uint8_t> realPacket(11);

  realPacket[0] = (uint8_t)ZWaveResponseCodes::SOF;
  realPacket[1] = 9; // length of frame
  realPacket[2] = uint8_t(ZWaveDirection::REQ); // request
  realPacket[3] = (uint8_t)ZWaveFunctionIds::ZW_SEND_DATA; // func send data
  realPacket[4] = nodeId; // node id
  realPacket[5] = 2; // payload length
  realPacket[6] = 0; // NO_OP
  realPacket[7] = 0;
  realPacket[8] = uint8_t(ZWaveTransmitOptions::TransmitACK) | uint8_t(ZWaveTransmitOptions::TransmitAutoRoute) | uint8_t(ZWaveTransmitOptions::TransmitExplore);
  realPacket[9] = nodeId; // callback id
  addCrc8(realPacket);

  return rawSendWaitCallback(realPacket, nodeId, getNextCallbackId());
}

template<class Impl>
bool Serial<Impl>::CreateNode(uint8_t nodeID) {
  try {
    _out.printInfo("Node ID is present: " + BaseLib::HelperFunctions::getHexString(nodeID));
    std::vector<uint8_t> data = std::vector<uint8_t>{1, 4, 0, (uint8_t)ZWaveFunctionIds::ZW_GET_NODE_PROTOCOL_INFO, nodeID, 0};
    std::vector<uint8_t> response;

    addCrc8(data);
    getResponse(0x0141, data, response);
    // now parse it!!!!
    _out.printInfo("Node ID protocol data: " + BaseLib::HelperFunctions::getHexString(response));

    ZWAVEXml::ZWAVEGenericDevice device;
    ZWAVEXml::ZWAVEDevice specdev;

    {
      std::lock_guard<std::mutex> lock(_servicesMutex);
      if (!services[nodeID].ParseSerialResponse(_homeId, nodeID, response)) {
        _out.printDebug("Error in parsing node protocol data");
        return false;
      }

      switch (services[nodeID].mode) {
        case ZWAVEService::node_mode_t::MODE_ALWAYSLISTENING:_out.printInfo("Always listening!");
          break;
        case ZWAVEService::node_mode_t::MODE_FREQUENTLYLISTENING:_out.printInfo("Frequently listening!");
          break;
        default:_out.printInfo("Wakeup device!");
          break;
      }

      device.key = services[nodeID].info[0];
      specdev.key = services[nodeID].info[1];
    }

    auto gendevit = GD::family->_commandClasses->genericDevices.find(device);
    if (gendevit != GD::family->_commandClasses->genericDevices.end()) {
      auto specdevit = gendevit->specificDevices.find(specdev);
      if (specdevit != gendevit->specificDevices.end())
        _out.printInfo("Generic dev: " + gendevit->name + " Specific: " + specdevit->name);
    }

    return true;
  }
  catch (const std::exception &ex) {
    GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
  }

  return false;
}

template<class Impl>
void Serial<Impl>::LoadedService(ZWAVEService *peerservice) {
  try {
    if (nullptr == peerservice || peerservice->versions.empty() || !peerservice->isSerial)
      return;

    auto fakeAddr = peerservice->GetFakeAddress();
    if (fakeAddr <= 1)
      return;

    std::lock_guard<std::mutex> lock(_servicesMutex);

    ZWAVEService &service = services[fakeAddr];

    service.nodeid = peerservice->nodeid;
    service.epid = peerservice->epid;

    service.addr.sin_addr.s_addr = peerservice->nodeid;
    service.addr.sin_port = 0;

    service.name = peerservice->name;
    service.host_name = peerservice->host_name;

    service.mode = peerservice->mode;

    service.nrEndpoints = peerservice->nrEndpoints;

    service.basicDeviceClass = peerservice->basicDeviceClass;

    if (peerservice->info.size() && service.info.empty()) {
      service.info = peerservice->info;
      if (!service.epid)
        service.AddMandatoryClasses(); // probably not needed, but ensure the mandatory classes are there, too
      if (peerservice->isSecured)
        service.RemoveSecurityClassFromNonSecure();
    }

    if (peerservice->versions.size()) {
      service.versions = peerservice->versions; // already has some version info in it
      service.versionsRetrieved = peerservice->versionsRetrieved;
    }
    if (peerservice->secureClasses.size() && service.secureClasses.empty()) {
      service.secureClasses = peerservice->secureClasses;
    }
    if (peerservice->secureVersions.size()) {
      service.secureVersions = peerservice->secureVersions;
      service.secureVersionsRetrieved = peerservice->secureVersionsRetrieved;
    }

    if (peerservice->manufacturerID && !service.manufacturerID)
      service.manufacturerID = peerservice->manufacturerID;
    if (peerservice->productType && !service.productType)
      service.productType = peerservice->productType;
    if (peerservice->productID && !service.productID)
      service.productID = peerservice->productID;
    if (peerservice->supportsSecurity)
      service.supportsSecurity = true;
    if (peerservice->isSecured)
      service.isSecured = true;
    if (peerservice->isSecured2)
      service.isSecured2 = true;
    if (peerservice->security2Level > 0)
      service.security2Level = peerservice->security2Level;
    if (peerservice->isAdded)
      service.isAdded = true;
    if (peerservice->isController)
      service.isController = true;

    if (peerservice->routing)
      service.routing = true;
    if (peerservice->beaming)
      service.beaming = true;
    if (peerservice->routingSlave)
      service.routingSlave = true;

    service.attemptedAskingForSecurity = true; // don't ask a loaded peer for security again

    if (service.nodeid) {
      service.isValidAddress = true; // mark it valid

      // do this only for wakeup devices, or else the online devices won't receive the 'get' packets at startup
      if (service.IsWakeupDevice()) {
        service.idsValid = peerservice->idsValid;
        service.isAdded = peerservice->isAdded;
      }
    }

    if (peerservice->versionReport.IsValid())
      service.versionReport = peerservice->versionReport;
  }
  catch (const std::exception &ex) {
    GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
  }
}

template<class Impl>
void Serial<Impl>::RequestNodeInfo(uint8_t nodeId) {
  try {
    _out.printInfo("Requesting info for Node 0x" + BaseLib::HelperFunctions::getHexString(nodeId));

    infoNode = nodeId;

    std::vector<uint8_t> data = std::vector<uint8_t>{(uint8_t)ZWaveResponseCodes::SOF, 4, uint8_t(ZWaveDirection::REQ), (uint8_t)ZWaveFunctionIds::ZW_REQUEST_NODE_INFO, nodeId, 0};
    addCrc8(data);

    std::vector<uint8_t> response;
    getResponse(0x0160, data, response, 1, 5);

    if (response.size() < 6 || 0 == response[4])
      _out.printInfo("Node 0x" + BaseLib::HelperFunctions::getHexString(nodeId) + " request info failed");
    else
      _out.printInfo("Node 0x" + BaseLib::HelperFunctions::getHexString(nodeId) + " request info succeeded");
  }
  catch (const std::exception &ex) {
    GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
  }
}

template<class Impl>
bool Serial<Impl>::IsWakeupDevice(uint8_t nodeId) {
  std::lock_guard<std::mutex> lock(_servicesMutex);
  if (services.find(nodeId) == services.end())
    return false;

  return services[nodeId].IsWakeupDevice();
}

template<class Impl>
void Serial<Impl>::sendPacket(std::shared_ptr<BaseLib::Systems::Packet> packet) {
  try {
    PZWavePacket zwavePacket = std::static_pointer_cast<ZWavePacket>(packet);

    uint8_t nodeId = (uint8_t)zwavePacket->destinationAddress();
    bool wakeupDevice = IsWakeupDevice(nodeId);

    bool secureDevice = Security0.IsSecurePacket(zwavePacket);

    if (enqueuePacket(packet, wakeupDevice, secureDevice))
      tryToSend((uint8_t)zwavePacket->destinationAddress(), wakeupDevice);
  }
  catch (const std::exception &ex) {
    GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
  }
}

template<class Impl>
void Serial<Impl>::sendPacket(std::shared_ptr<BaseLib::Systems::Packet> packet, bool wakeupDevice, bool secureDevice) {
  PZWavePacket zwavePacket = std::static_pointer_cast<ZWavePacket>(packet);

  if (enqueuePacket(packet, wakeupDevice, secureDevice))
    tryToSend((uint8_t)zwavePacket->destinationAddress(), wakeupDevice);
}

// this is used only by serial transport TX
template<class Impl>
void Serial<Impl>::sendPacketImmediately(std::shared_ptr<BaseLib::Systems::Packet> packet) {
  PZWavePacket zwavePacket = std::static_pointer_cast<ZWavePacket>(packet);

  // the trick here is to put it into the 'online' queue
  if (enqueueTransportPacket(packet))
    tryToSend((uint8_t)zwavePacket->destinationAddress(), false);
}

template<class Impl>
void Serial<Impl>::_tryToSend(uint32_t addr, bool wkupDevice, bool trymore) {
  //++detachedThreads;

  try {
    bool sendingTransport = false;

    // RX sent packets will have priority
    PZWavePacket myPacket = queues.GetTransportPacket();
    if (myPacket) {
      _out.printInfo("Info: RX transport session packet available, sending a transport packet");

      curSendingPacket = myPacket;

      sendingTransport = true;
    } else {
      myPacket = HighLevel.transportSessionsTX->getNextSegment(); // will return null packet if no session is active
      if (myPacket) {
        _out.printInfo("Info: TX transport session active, sending a segment");

        const uint8_t nodeIdAddr = (uint8_t)myPacket->destinationAddress();
        if (transportSessionsRX->IsActive(nodeIdAddr)) {
          curSendingPacket.reset();

          _out.printInfo("Info: RX transport session active, not sending a segment yet");
          //--detachedThreads;
          return; // while receiving segments for the same addr is active, do not send transport segments
        }

        sendingTransport = true;
      }
    }

    std::unique_lock<std::mutex> lock(_cmdAccessMutex);

    if (curSendingPacket && !myPacket) {
      //--detachedThreads;
      return /*false*/;
    }

    bool wakeup = wkupDevice; // can get modified by the following call
    if (myPacket)
      _out.printInfo("Info: Trying to send a transport session packet.");
    else
      myPacket = queues.GetPacketFromQueues(addr, wakeup, trymore);

    if (!myPacket) {
      //--detachedThreads;
      return;
    }

    //Send packet

    const uint8_t nodeId = (uint8_t)myPacket->destinationAddress();
    const uint8_t endpId = myPacket->endPoint;

    const uint8_t curClass = myPacket->commandClass();
    const uint8_t curCmd = myPacket->commandCode();

    if (!sendingTransport)
      curSendingPacket = myPacket;

    bool Wait = true;
    ZWAVECommands::WakeUpNoMoreInformation noMore;
    if (noMore.GetClass() == curClass && noMore.GetCmd() == curCmd) {
      Wait = false;
      myPacket->hasWaitThread = false;
      _out.printInfo("Info: Sending wakeup no more information packet.");
    }

    lock.unlock();

    bool supportsTransport = false;
    bool supportsSecurity2 = false;

    if (!sendingTransport) {
      std::lock_guard<std::mutex> lockServ(_servicesMutex);
      if (services.find(nodeId) != services.end()) {
        ZWAVECommands::Security2CommandsSupportedGet getClassesS2;
        bool isSpecialS2GetClasses = myPacket->commandClass() == getClassesS2.GetClass() && myPacket->commandCode() == getClassesS2.GetCmd();
        supportsSecurity2 = services[nodeId].isSecured2 || isSpecialS2GetClasses;

        if (services[nodeId].security2Level == 0)
          supportsSecurity2 = false; // actually, it's still S0 (S2 'legacy S0' but still S0, the difference is only in KEX and perhaps on how you can query for supported classes

        supportsTransport = services[nodeId].SupportsTransport();
      }
    }

    bool secure = false;
    const bool secure2 = (supportsSecurity2 && !sendingTransport) ? Security2.IsSecurePacket(myPacket) : false;
    if (!secure2 && !sendingTransport)
      secure = Security0.IsSecurePacket(myPacket);

    if (endpId) {
      myPacket = SerialHL<Serial<Impl>>::MultiEncapsulate(myPacket, endpId);
    }

    if (Wait) {
      waitingThread.WaitForWaitThreadToFinishJob();
      waitingThread.UnsetCmdFinished();
      waitingThread.StartWaiting(nodeId, 3);
    }

    if (secure2)
      Security2.SendSecurePacket(nodeId, myPacket, lock/*, wakeup*/);
    else if (secure)
      Security0.SendSecurePacket(nodeId, myPacket, lock/*, wakeup*/);
    else {
      _out.printInfo("Info: Sending the packet normally");

      if (!sendingTransport && supportsTransport && !myPacket->transportSession && myPacket->NeedsTransportSession()) {
        _out.printInfo("Info: Packet needs transport session, sending it through a transport session");

        HighLevel.transportSessionsTX->SetPacket(myPacket);
        myPacket = HighLevel.transportSessionsTX->getNextSegment();

        if (transportSessionsRX->IsActive(nodeId)) {
          curSendingPacket.reset();
          _out.printInfo("Info: RX transport session active, not sending a segment yet");
          //--detachedThreads;
          return; // while receiving segments for the same addr is active, do not send transport segments
        }

        //curSendingPacket = myPacket;
      }

      if (myPacket) {
        const uint8_t callbackReply = myPacket->callbackReply;
        const uint8_t callbackId = sendingTransport ? 0 : (callbackReply ? callbackReply : getNextCallbackId());
        sendCmdPacket(nodeId, callbackId, myPacket->payload());
      }
    }

    _lastPacketSent = BaseLib::HelperFunctions::getTime();
  }
  catch (const std::exception &ex) {
    _out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
  }

  //--detachedThreads;
}

template<class Impl>
bool Serial<Impl>::tryToSend(uint32_t addr, bool wkupDevice, bool trymore) {
  try {
    if (networkAdmin._networkManagement) {
      _out.printDebug("tryToSend: Nothing done, in network management");
      return false;
    } else if (curSendingPacket && !HighLevel.transportSessionsTX->IsActive(addr)) {
      _out.printDebug("tryToSend: Nothing done, currently a sending packet is set");
      return false;
    } else if (!_initComplete) {
      _out.printInfo("Info: tryToSend: Waiting one second, because init is not complete.");
      std::this_thread::sleep_for(std::chrono::milliseconds(1000));
      if (!_initComplete) {
        _out.printWarning("Warning: tryToSend: !!!Not!!! sending packet, because init is not complete.");
        return false;
      }
    }

    TryToSendJob job(addr, wkupDevice, trymore);
    m_tryToSendWorker.AddJob(job);

    return true;
  }
  catch (const std::exception &ex) {
    _out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
  }

  return false;
}

template<class Impl>
void Serial<Impl>::RemoveSentPacket(PZWavePacket packet, bool successSending) {
  try {
    if (!packet)
      return; // nothing to remove

    auto curSave = curSendingPacket;
    if (curSave && curSave->getPacketNumber() == packet->getPacketNumber())
      curSendingPacket.reset();

    const uint8_t nodeId = (uint8_t)(packet->destinationAddress() & 0xff);

    const bool secure = Security0.IsSecurePacket(packet);
    const bool wakeupDevice = IsWakeupDevice(nodeId);

    if (!successSending && packet->endPoint && ZWAVEXml::ZWAVECmdClasses::IsVersionCommandGetPacket(packet->commandClass(), packet->commandCode())) {
      const uint8_t clsToCheck = packet->commandFirstByte();

      if (IsVersionRetrievedInRootDevice(nodeId, clsToCheck)) {
        uint8_t version = 0;
        {
          std::lock_guard<std::mutex> lock(_servicesMutex);
          if (services.find(nodeId) != services.end()) {
            ZWAVEService &service = services[nodeId];

            version = service.GetSupportedClassVersion(clsToCheck);
          }
        }

        if (version) {
          _out.printInfo("Info: Setting version: " + std::to_string(int(version)) + " for class: 0x" + BaseLib::HelperFunctions::getHexString(int(clsToCheck)) + " for channel: " + std::to_string(int(packet->endPoint)) + " for node id: 0x"
                             + BaseLib::HelperFunctions::getHexString(int(nodeId)) + " from root device");

          ZWAVECommands::VersionCommandClassReport report;
          report.SetValue(clsToCheck);
          report.SetVersion(version);
          std::vector<uint8_t> pack = report.GetEncoded();

          // don't call the implementation in this class, it might end up in a recursive loop
          // the processing in there is useless, anyway, the packet is being removed already
          IZWaveInterface::processPacket(nodeId, packet->endPoint, pack, 0, 0);
        }
      }
    }
    /*
    if (secure && packet->OveflowsSecureEncapsulation() && !packet->secondSecureFrame)
    {
        // don't remove it
        if (successSending) packet->secondSecureFrame = true;
        return;
    }
    */

    queues.RemoveSentPacket(nodeId, wakeupDevice, packet, secure);
  }
  catch (const std::exception &ex) {
    GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
  }
}

template<class Impl>
void Serial<Impl>::NotifyWakeup(uint32_t addr) {
  try {
    _out.printInfo("Notify Wakeup for serial called");

    bool firstWakeup = false;
    bool requestInfo = false;
    {
      std::lock_guard<std::mutex> lock(_servicesMutex);
      ZWAVEService &service = services[(uint8_t)addr];

      if (service.info.size() <= 2)
        requestInfo = true;

      firstWakeup = service.firstWakeup;
      service.firstWakeup = false;
    }

    if (requestInfo) {
      retryno = 0;
      RequestNodeInfo((uint8_t)addr);
    }

    // if there are no packets in the queue, this should put the device to sleep
    // but not the first wakup, then 'get' packets are sent
    if (!firstWakeup) {
      // maybe this should be added with a delay?
      ZWAVECommands::WakeUpNoMoreInformation noMore;
      std::vector<uint8_t> packetdata = noMore.GetEncoded();

      PZWavePacket packet = std::make_shared<ZWavePacket>(packetdata);
      packet->setDestinationAddress(addr);
      packet->port = 0;
      packet->endPoint = 0;
      packet->expectsResponse = false;

      if (GD::bl->debugLevel >= 4)
        GD::out.printInfo("Info: Enqueing wakeup no more information packet from notify wakeup");

      enqueuePacket(packet, true);
    }

    // now deal with wakeup in the normal manner: start sending the packets for this device
    tryToSend(addr, true);
  }
  catch (const std::exception &ex) {
    GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
  }
}

template<class Impl>
void Serial<Impl>::ReceivedSomeResponse() {
  try {
    _out.printInfo("Received some response");

    // failure or success, notify the writing thread to end as well
    _request.Notify();

//    std::thread([this, success]{
    std::unique_lock<std::mutex> lock(_cmdAccessMutex);

    auto curpack = curSendingPacket;

    lock.unlock();

    if (curpack) {
      _out.printInfo("Received some response for the packet: " + BaseLib::HelperFunctions::getHexString(curpack->payload()));

      uint8_t addr = (uint8_t)curpack->destinationAddress();

      if (/*success &&*/ HighLevel.transportSessionsTX->IsActive(addr)) {
        waitingThread.NotifyCmdFinished();
        tryToSend(addr, false); // wakeup does not matter for transport
      }
    }
  }
  catch (const std::exception &ex) {
    GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
  }
}

template<class Impl>
void Serial<Impl>::ReceivedResponse(bool success, bool checkInTransport) {
  try {
    _out.printInfo(std::string("Received response: ") + (success ? "success" : "failure"));

    // failure or success, notify the writing thread to end as well
    _request.Notify();

    std::unique_lock<std::mutex> lock(_cmdAccessMutex);

    auto curpack = curSendingPacket;

    lock.unlock();

    if (curpack) {
      _out.printInfo("Received response for the packet: " + BaseLib::HelperFunctions::getHexString(curpack->payload()));

      uint8_t addr = (uint8_t)curpack->destinationAddress();

      if (checkInTransport && /*success &&*/ HighLevel.transportSessionsTX->IsActive(addr)) {
        waitingThread.NotifyCmdFinished();
        tryToSend(addr, false); // wakeup does not matter for transport

        return;
      }

      lock.lock();

      ZWAVECommands::WakeUpNoMoreInformation noMore;

      // this one was already removed from the queue if sent, to avoid sending it several times
      if (noMore.GetClass() == curpack->commandClass() && noMore.GetCmd() == curpack->commandCode()) {
        curSendingPacket.reset();

        lock.unlock();

        tryToSend(addr, IsWakeupDevice(addr)); // just in case

        return;
      }

      if (success)
        ++curpack->ack;
      else
        curSendingPacket.reset(); // will remain in the queue, try again

      lock.unlock();

      // end the waiting thread only if it's a canceled send (NACK) or if it's a packet that does not expect a response
      if ((!curpack->expectsResponse /*&& !curpack->transportSession*/) || !success) {
        _out.printInfo("Finished dealing with the packet: " + BaseLib::HelperFunctions::getHexString(curpack->payload()) + ", notifying the wait thread to finish...");
        if (curpack->hasWaitThread)
          waitingThread.NotifyCmdFinished();

        curSendingPacket.reset(); //just in case is was stopped for some other reason before
      } else if (curpack->expectsResponse) {
        _out.printInfo("The packet: " + BaseLib::HelperFunctions::getHexString(curpack->payload()) + " still expects a report response...");
        waitingThread.RestartWaitThread(addr, 3);
      } else if (curpack->transportSession)
        _out.printInfo("The packet using a transport session: " + BaseLib::HelperFunctions::getHexString(curpack->payload()) + " still expects a segment complete response...");

      if (success) // was sent successfully, check if it's a secure encapsulated packet
      {
        const bool secure = Security0.IsSecurePacket(curpack);

        // if it is, does it overflow and it's only the first frame?
        if (secure && curpack->OverflowsSecureEncapsulation() && !curpack->secondSecureFrame) {
          // yes... now send the second frame
          curpack->secondSecureFrame = true;
          // don't remove it
          success = false; // success only if the second one is sent successfully
        }
      }

      // remove the current packet if send is a success and it's not expecting a response
      if (success && !curpack->expectsResponse)
        RemoveSentPacket(curpack, true);

      if (!curpack->expectsResponse || !success)
        tryToSend(addr, IsWakeupDevice(addr));
    } else
      waitingThread.NotifyCmdFinished(); // stop the waiting thread anyway
  }
  catch (const std::exception &ex) {
    GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
  }
}

template<class Impl>
bool Serial<Impl>::SupportsVersion(uint8_t nodeId, uint8_t channel) {
  try {
    std::lock_guard<std::mutex> lock(_servicesMutex);

    if (services.find(nodeId) == services.end())
      return false;

    ZWAVEService &service = services[nodeId];

    return service.SupportsVersion();
  }
  catch (const std::exception &ex) {
    GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
  }

  return false;
}

template<class Impl>
bool Serial<Impl>::SupportsTransportSession(uint8_t nodeId) {
  try {
    std::lock_guard<std::mutex> lock(_servicesMutex);

    if (services.find(nodeId) == services.end())
      return false;

    ZWAVEService &service = services[nodeId];

    return service.SupportsTransport();
  }
  catch (const std::exception &ex) {
    GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
  }

  return false;
}

template<class Impl>
bool Serial<Impl>::IsVersionRetrievedInRootDevice(uint32_t addr, uint8_t cls) {
  try {
    const uint8_t nodeId = addr & 0xff; //to be sure

    std::lock_guard<std::mutex> lock(_servicesMutex);

    if (services.find(nodeId) == services.end())
      return false;

    ZWAVEService &service = services[nodeId];

    return service.IsClassVersionRetrieved(cls);
  }
  catch (const std::exception &ex) {
    GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
  }

  return false;
}

/*
template<class Impl> void Serial<Impl>::Backup()
{
    if (!IsFunctionSupported(int(ZWaveFunctionIds::FUNC_ID_NVM_BACKUP_RESTORE)))
    {
        _out.printInfo("Backup/restore not supported");
        return;
    }
    networkAdmin.StartBackup("Backup" + getID() + ".bin");
}

template<class Impl> void Serial<Impl>::Restore()
{
    if (!IsFunctionSupported(int(ZWaveFunctionIds::FUNC_ID_NVM_BACKUP_RESTORE)))
    {
        _out.printInfo("Backup/restore not supported");
        return;
    }
    networkAdmin.StartRestore("Backup" + getID() + ".bin");
}
*/

}
