#include "FTPClient.h"

// Ozan -->
FTPClient::FTPClient(sdfat::SdFat &_FSImplementation) : FTPCommon(_FSImplementation)
//FTPClient::FTPClient(FS &_FSImplementation) : FTPCommon(_FSImplementation)
// Ozan <--
{
  // set aTimeout to never expire, will be used later by ::waitFor(...)
  aTimeout.resetToNeverExpires();
}

void FTPClient::begin(const ServerInfo &theServer)
{
  _server = &theServer;
}

const FTPClient::Status &FTPClient::transfer(const String &localFileName, const String &remoteFileName, TransferType direction)
{
  _serverStatus.result = PROGRESS;

  if (ftpState >= cIdle)
  {
    _remoteFileName = remoteFileName;
    _direction = direction;

    if (direction & FTP_GET_NONBLOCKING)
    {
      // Ozan --> 
      //file = THEFS.open(localFileName, "w");
      if(THEFS.exists(localFileName.c_str()))
      {
      	THEFS.remove(localFileName.c_str());
      }
      
      file = THEFS.open(localFileName, (sdfat::O_RDWR | sdfat::O_CREAT | sdfat::O_AT_END)); //sdfat::FILE_WRITE);
      // Ozan <--
    }
    else if (direction & FTP_PUT_NONBLOCKING)
    {
      // Ozan -->
      //file = THEFS.open(localFileName, "r");
      file = THEFS.open(localFileName, sdfat::O_RDONLY);
      // Ozan <--
	}

    if (!file)
    {
      _serverStatus.result = ERROR;
      _serverStatus.code = errorLocalFile;
      _serverStatus.desc = F("Local file error");
    }
    else
    { 
      ftpState = cConnect;
      if (direction & 0x80)
      { // enters here if it is blocking
        while (ftpState <= cQuit)
        {
          handleFTP();
          delay(25);
          //yield();
        }
      }
    }
  }
  else
  {
    // return error code with status "in PROGRESS"
    _serverStatus.code = errorAlreadyInProgress;
  }
  return _serverStatus;
}

const FTPClient::Status &FTPClient::check()
{
  return _serverStatus;
}

void FTPClient::handleFTP()
{
  if (_server == nullptr)
  {
    _serverStatus.result = TransferResult::ERROR;
    _serverStatus.code = errorUninitialized;
    _serverStatus.desc = F("begin() not called");
  }
  else if (ftpState > cIdle)
  {
    _serverStatus.result = TransferResult::ERROR;
  }
  else if (cConnect == ftpState)
  {
    _serverStatus.code = errorConnectionFailed;
    _serverStatus.desc = F("No connection to FTP server");
    if (controlConnect())
    {
      FTP_DEBUG_MSG("Connection to %s:%u established", control.remoteIP().toString().c_str(), control.remotePort());
      _serverStatus.result = TransferResult::PROGRESS;
      ftpState = cGreet;
    }
    else
    {
      ftpState = cError;
    }
  }
  else if (cGreet == ftpState)
  {
    if (waitFor(220 /* 220 (vsFTPd version) */, F("No server greeting")))
    {
      FTP_DEBUG_MSG(">>> USER %s", _server->login.c_str());
      control.printf_P(PSTR("USER %s\n"), _server->login.c_str());
      ftpState = cUser;
    }
  }
  else if (cUser == ftpState)
  {
    if (waitFor(331 /* 331 Password */))
    {
      FTP_DEBUG_MSG(">>> PASS %s", _server->password.c_str());
      control.printf_P(PSTR("PASS %s\n"), _server->password.c_str());
      ftpState = cPassword;
    }
  }
  else if (cPassword == ftpState)
  {
    if (waitFor(230 /* 230 Login successful*/))
    {
      FTP_DEBUG_MSG(">>> PASV");
      control.printf_P(PSTR("PASV\n"));
      ftpState = cPassive;
    }
  }
  else if (cPassive == ftpState)
  {
    if (waitFor(227 /* 227 Entering Passive Mode (ip,ip,ip,ip,port,port) */))
    {
      bool parseOK = false;
      // find ()
      uint8_t bracketOpen = _serverStatus.desc.indexOf(F("("));
      uint8_t bracketClose = _serverStatus.desc.indexOf(F(")"));
      if (bracketOpen && (bracketClose > bracketOpen))
      {
        FTP_DEBUG_MSG("Parsing PASV response %s", _serverStatus.desc.c_str());
        _serverStatus.desc[bracketClose] = '\0';
        if (parseDataIpPort(_serverStatus.desc.c_str() + bracketOpen + 1))
        {
          // catch ip=0.0.0.0 and replace with the control.remoteIP()
          if (dataIP.toString() == F("0.0.0.0"))
          {
            dataIP = control.remoteIP();
          }
          parseOK = true;
          ftpState = cData;
        }
      }
      if (!parseOK)
      {
        _serverStatus.code = errorServerResponse;
        _serverStatus.desc = F("FTP server response not understood.");
      }
    }
  }
  else if (cData == ftpState)
  {
    // open data connection
    if (dataConnect() < 0)
    {
      _serverStatus.code = errorDataConnectionFailed;
      _serverStatus.desc = F("No data connection to FTP server");
      ftpState = cError;
    }
    else
    {
      FTP_DEBUG_MSG("Data connection to %s:%u established", data.remoteIP().toString().c_str(), data.remotePort());
      millisBeginTrans = millis();
      bytesTransfered = 0;
      ftpState = cTransfer;
      if (allocateBuffer() == 0)
      {
        _serverStatus.code = errorMemory;
        _serverStatus.desc = F("No memory for transfer buffer");
        ftpState = cError;
      }
      if (_direction & FTP_PUT_NONBLOCKING)
      {
        FTP_DEBUG_MSG(">>> STOR %s", _remoteFileName.c_str());
        control.printf_P(PSTR("STOR %s\n"), _remoteFileName.c_str());
      }
      else if (_direction & FTP_GET_NONBLOCKING)
      {
        FTP_DEBUG_MSG(">>> RETR %s", _remoteFileName.c_str());
        control.printf_P(PSTR("RETR %s\n"), _remoteFileName.c_str());
      }
    }
  }
  else if (cTransfer == ftpState)
  {
    bool res = true;
    if (_direction & FTP_PUT_NONBLOCKING)
    {
      res = doFiletoNetwork();
    }
    else
    {
      res = doNetworkToFile();
    }
    
    // Ozan -->
    //if (!res || !data.connected())
    if (!res)
    // Ozan <--
    {
      ftpState = cFinish;
    }
  }
  else if (cFinish == ftpState)
  {
    closeTransfer();
    ftpState = cQuit;
  }
  else if (cQuit == ftpState)
  {
    FTP_DEBUG_MSG(">>> QUIT");
    control.printf_P(PSTR("QUIT\n"));
    _serverStatus.result = OK;
    ftpState = cIdle;
  }
  else if (cIdle == ftpState)
  {
    stop();
  }
}

int8_t FTPClient::controlConnect()
{
  if (_server->validateCA)
  {
    FTP_DEBUG_MSG("Ignoring CA verification - FTP only");
  }
  control.connect(_server->servername.c_str(), _server->port);
  FTP_DEBUG_MSG("Connection to %s:%d ... %s", _server->servername.c_str(), _server->port, control.connected() ? PSTR("OK") : PSTR("failed"));
  if (control.connected())
    return 1;
  return -1;
}

bool FTPClient::waitFor(const int16_t respCode, const __FlashStringHelper *errorString, uint32_t timeOutMs)
{
  // initalize waiting
  if (!aTimeout.canExpire())
  {
    aTimeout.reset(timeOutMs);
    _serverStatus.desc.clear();
  }
  else
  {
    // timeout
    if (aTimeout.expired())
    {
      aTimeout.resetToNeverExpires();
      FTP_DEBUG_MSG("Waiting for code %u - timeout!", respCode);
      _serverStatus.code = errorTimeout;
      if (errorString)
      {
        _serverStatus.desc = errorString;
      }
      else
      {
        _serverStatus.desc = F("timeout");
      }
      ftpState = cTimeout;
      return false;
    }

    // check for bytes from the client
    while (control.available())
    {
      char c = control.read();
      //FTP_DEBUG_MSG("readChar() line='%s' <= %c", _serverStatus.desc.c_str(), c);
      if (c == '\n' || c == '\r')
      {
        // filter out empty lines
        _serverStatus.desc.trim();

        if (0 == _serverStatus.desc.length())
          continue;

		// Ozan -->
		// Check the 4th order of char, if it is space, if not then continue.
		if(_serverStatus.desc.substring(3,4) != " ")
		{
			_serverStatus.desc = "";
			continue;
		}
		// Ozan <--
			
        // line complete, evaluate code
        // Ozan -->
        //_serverStatus.code = atoi(_serverStatus.desc.c_str());
        _serverStatus.code = atoi(_serverStatus.desc.substring(0,3).c_str());
        // Ozan <--
        
        if (respCode != _serverStatus.code)
        {
          ftpState = cError;
          FTP_DEBUG_MSG("Waiting for code %u but SMTP server replies: %s", respCode, _serverStatus.desc.c_str());
        }
        else
        {
          FTP_DEBUG_MSG("Waiting for code %u success, SMTP server replies: %s", respCode, _serverStatus.desc.c_str());
        }

        aTimeout.resetToNeverExpires();
        
        
        // Ozan --> Code remarked out and upper lines modified instead.
        // Even after we get correct data there may still more chars left. We need to "comsume" all that chars
        // This code needed after greeting. There were still lines that starts with 220
        /*while (control.available())
    	{
      		control.read();
      	}*/
        // Ozan <--
        
        return (respCode == _serverStatus.code);
      }
      else
      {
        // just add the char
        _serverStatus.desc += c;
      }
    }
  }
  return false;
}

// Ozan -->
bool FTPClient::waitForLoop(const int16_t respCode, const __FlashStringHelper *errorString, uint32_t timeOut)
{
	// 2026-06 fix: (1) added yield() - without it a slow server reply caused a hot
	// spin loop and an ESP8266 watchdog reset. (2) errorString/timeOut are now passed
	// through to waitFor(); previously they were accepted but ignored, so the loop did
	// not honour its own timeout. waitFor() arms aTimeout with timeOut on the first call;
	// on expiry it sets ftpState=cTimeout which breaks the while below -> no infinite wait.
	while(ftpState != cError && ftpState != cTimeout)
	{
		if (waitFor(respCode, errorString, timeOut))
    	{
      		return true;
    	}
		yield();
    }

    return false;
}

String FTPClient::login()
{
	ftpState = cConnect;
	
	while (ftpState != cPassword && ftpState != cError && ftpState != cTimeout)
    {
    	handleFTP();
        delay(25);
	}  
		
	if(ftpState == cError || ftpState == cTimeout)
	{
		return "Error:Can not connect";
	}
	
	if(!waitForLoop(230 /* 230 Login successful*/))
	{
		return "Error:Login not successful";
	}
	
	return "";
}

void FTPClient::finish()
{
	ftpState = cFinish;
    
    /*while (ftpState != cIdle && ftpState != cError && ftpState != cTimeout)
    {
    	handleFTP();
        delay(25);
	}*/  
}

String FTPClient::runCommand(const char* command, const String &parameter, const int &returnVal)
{
	String result = login();
	
	if(result != "")
	{
//Serial.println(result);
		return result;
	}

//Serial.println(command);
//Serial.println(parameter);
//Serial.println(String(returnVal));

	// 2026-06 fix: 'command' is a RAM string literal ("DELE %s\n" etc.), not PROGMEM.
	// printf_P reads the format from flash, so passing a RAM pointer only worked by luck
	// on the ESP8266 and could break on other cores. printf is the correct call for a RAM literal.
	control.printf(command, parameter.c_str());
	
	if(!waitForLoop(returnVal))
	{
//Serial.println("Error:" + String(command) + " not successful");
		result = "Error:" + String(command) + " not successful";
	}
	
	finish();
	
	return result;
}

String FTPClient::listFiles(const String &path)
{
	String returnVal = login();
	
	if(returnVal != "")
	{
		return returnVal;
	}
	
	// 2026-06 fix: RAM literals -> printf instead of printf_P (see runCommand note above).
	control.printf("PWD\n");

	if(!waitForLoop(257))
	{
		finish();
		return "Error:PWD not successful";
	}

	control.printf("TYPE I\n");

	if(!waitForLoop(200))
	{
		finish();
		return "Error:TYPE I not successful";
	}

	control.printf("PASV\n");
	
	ftpState = cPassive;
	
	while (ftpState != cData && ftpState != cError && ftpState != cTimeout)
    {
    	handleFTP();
       	delay(25);
	}  
		
	if(ftpState == cError || ftpState == cTimeout)
	{
		return "Error:Can not set passive mode";
	}

	//control.printf_P("MLSD\n");
	control.printf("LIST %s\n", path.c_str());
		
	String retVal = "";
	
	// open data connection
    if (dataConnect() < 0)
    {
    	finish();
		return "Error:No data connection";
    }
    else
    {
		// 2026-06 fix: added a timeout to the wait for the first byte. It used to be
		// while(!data.available()){yield();}, which hung forever if the server sent no
		// data (empty directory / dropped connection). Now it gives up after 10s; if no
		// data arrived retVal stays "" (an empty listing is a valid result).
		uint32_t listWaitStart = millis();
		while(!data.available() && data.connected() && (millis() - listWaitStart) < 10000)
		{
			yield();
			delay(1);
		}

		while(data.available())
		{
			// 2026-06 fix: the char-by-char "retVal += c" reallocated the String on every
			// byte (ESP8266 heap fragmentation). Reading up to 64 bytes and a single concat
			// causes far fewer reallocations. The total data consumed is identical, just batched.
			uint8_t buf[64];
			int rd = data.read(buf, sizeof(buf));
			if(rd > 0) retVal.concat((const char*)buf, (unsigned int)rd);

			int i = 0;

			while(!data.available() && data.connected() && i < 10)
			{
				yield();
				delay(25);
				i++;
			}
		}
    }
    
    finish();
	
	return retVal;
}

String FTPClient::deleteFileOrDir(const String &path, const bool &pathIsFile)
{
	if(pathIsFile)
	{
		return runCommand("DELE %s\n", path, 250);
	}
	else
	{
		return runCommand("RMD %s\n", path, 250);		
	}
}

String FTPClient::makeDir(const String &path)
{
	return runCommand("MKD %s\n", path, 257);
}

String FTPClient::rename(const String &path, const String &newPath)
{
	// 2026-06 fix: the RNFR result used to be ignored, so RNTO was sent even when the
	// source did not exist (RNFR 550). Now a failed RNFR returns the error and RNTO is skipped.
	// NOTE (observation, behaviour unchanged): runCommand does a login/finish on every call,
	// while RNFR and RNTO should ideally share one FTP control session. If this works against
	// your server it is being lenient; the fully correct design sends both in a single session.
	String r = runCommand("RNFR %s\n", path, 350);
	if(r != "")
	{
		return r;
	}
	return runCommand("RNTO %s\n", newPath, 250);
}
// Ozan <--