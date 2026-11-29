/* Speeduino SPIAsEEPROM Library v.2.0.4
 * Copyright (C) 2020 by Tjeerd Hoogendijk
 * Created by Tjeerd Hoogendijk - 21/09/2019
 * Updated by Tjeerd Hoogendijk - 19/04/2020
 * Updated by Tjeerd Hoogendijk - 21/07/2020 no new version number
 *
 * This file is part of the Speeduino project. This library started out for
 * Winbond SPI flash memory modules. As of version 2.0 it also works with internal
 * flash memory of the STM32F407. In its current form it enables reading
 * and writing individual bytes as if it where an AVR EEPROM. When the begin() 
 * function is called for the first time it will "format" the flash chip. 
 * !!!!THIS DESTROYS ANY EXISTING DATA ON THE FLASH!!!!
 *  
 * This Library is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This Library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License v3.0
 * along with the Speeduino SPIAsEEPROM Library.  If not, see
 * <http://www.gnu.org/licenses/>.
 */
#include "SPIAsEEPROM.h"

#if !defined(STM32F1) || defined(STM32F1xx) || defined(STM32F103xB) || defined(STM32F103C8)

FLASH_EEPROM_BaseClass::FLASH_EEPROM_BaseClass(EEPROM_Emulation_Config config)
{
    //Class indicating if the emulated EEPROM flash is initialized  
   _EmulatedEEPROMAvailable=false;

    //Class variable storing number of ones counted in address translation block
    _nrOfOnes = 0;

    //Class variable storing what sector we are working in.
    _sectorFlash = 0;

    //Class variable storing what flash address we are working in.
    _addressFLASH = 0;

    //Class bool indicating if the flash is initialized and available for use
    _FlashAvailable=false;

    //save configuration 
    _config = config;

    _Flash_Size_Used = _config.Flash_Sectors_Used*_config.Flash_Sector_Size;
    _Flash_Size_Per_EEPROM_Byte = _config.Flash_Sector_Size/(_config.EEPROM_Bytes_Per_Sector +1);
    _Addres_Translation_Size = _Flash_Size_Per_EEPROM_Byte/8;
    _EEPROM_Emulation_Size = _config.Flash_Sectors_Used*_config.EEPROM_Bytes_Per_Sector;
}

int8_t FLASH_EEPROM_BaseClass::initialize(bool flashavailable)
{
    bool formatted = false;
    _FlashAvailable = flashavailable;
    _EmulatedEEPROMAvailable = false;

    if(_FlashAvailable)
    {
      formatted = checkForMagicNumbers(); 

      //If not formatted format flash. This takes 10 seconds or more!
      if(!formatted){
        clear();
        //check if format succeeded
        formatted = checkForMagicNumbers();
      }

      if(formatted){_EmulatedEEPROMAvailable=true;}
    }
    return _EmulatedEEPROMAvailable;
}

byte FLASH_EEPROM_BaseClass::read(uint16_t addressEEPROM){
    //version 0.1 does not check magic number

    byte EEPROMbyte;
   
    //Check if address is outside of the maximum. return zero if address is out of range.
    if (addressEEPROM >= _EEPROM_Emulation_Size){addressEEPROM = _EEPROM_Emulation_Size - 1; return 0;}  
    
    //Check at what flash sector the EEPROM byte information resides 
    _sectorFlash = addressEEPROM/_config.EEPROM_Bytes_Per_Sector;

    //Check at what flash address the EEPROM byte information resides 
    _addressFLASH = (_sectorFlash*_config.Flash_Sector_Size) + ((addressEEPROM % _config.EEPROM_Bytes_Per_Sector) + 1) * _Flash_Size_Per_EEPROM_Byte;

    //reset buffer to all 0xFF
    for (uint32_t i = 0; i < _Flash_Size_Per_EEPROM_Byte; i++)
    {
        _ReadWriteBuffer[i] = 0xFF;
    }

    //read address translation part
    readFlashBytes(_addressFLASH, _ReadWriteBuffer, _Addres_Translation_Size);

    //calculate address of the valid data by counting the bits in the Address translation section
    _nrOfOnes = count(_ReadWriteBuffer, _Addres_Translation_Size);
    
    //Bring number of ones within specification of buffer size. 
    if(_nrOfOnes >=_Flash_Size_Per_EEPROM_Byte){_nrOfOnes =_Flash_Size_Per_EEPROM_Byte;}

    //If it is the first read after clear (all ones still set), return 0xFF;
    if (_nrOfOnes==_Flash_Size_Per_EEPROM_Byte){
      EEPROMbyte = 0xFF;
    }else{
      byte tempBuf[1]; 
      //read actual eeprom value of flash
      readFlashBytes(_addressFLASH+_nrOfOnes, tempBuf, 1);
      EEPROMbyte = tempBuf[0];
      //make buffer correct, because write function expects a correct buffer.
      _ReadWriteBuffer[_nrOfOnes] = EEPROMbyte;
    }
    
    return EEPROMbyte;
}

int8_t FLASH_EEPROM_BaseClass::write(uint16_t addressEEPROM, byte val){    
    //Check if address is outside of the maximum. limit to get inside maximum and return an error.
    if (addressEEPROM >= _EEPROM_Emulation_Size){addressEEPROM = _EEPROM_Emulation_Size - 1; return -1;}  
    
    //read the current value
    uint8_t readValue = read(addressEEPROM);

    //After reading the current byte all global variables containing information about the address are set correctly. 

    //only write if value is changed. 
    if (readValue != val){
      //Check if section is full and an erase must be performed.
      if (_nrOfOnes < _Addres_Translation_Size + 1){

        //First read all the values in this sector that will get destroyed when erasing
        byte tempBuf[_config.EEPROM_Bytes_Per_Sector];
        for(uint16_t i = 0; i<_config.EEPROM_Bytes_Per_Sector; i++){
            uint16_t TempEEPROMaddress = (_sectorFlash*_config.EEPROM_Bytes_Per_Sector) + i;
            tempBuf[i] = read(TempEEPROMaddress);
        }

        //Now erase the sector
        eraseFlashSector(_sectorFlash*_config.Flash_Sector_Size, _config.Flash_Sector_Size);

        //Write the magic numbers 
        writeMagicNumbers(_sectorFlash);

        //write all the values back
        for(uint16_t i=0; i<_config.EEPROM_Bytes_Per_Sector; i++){
            write((_sectorFlash*_config.EEPROM_Bytes_Per_Sector) + i, tempBuf[i]);
        }

        //Do not forget to write the new value!
        write(addressEEPROM, val);

        //Return we have written a whole sector. 
        return 0xFF;
        
      }

      //determine the address of the byte in the address translation section where one bit must be reset when writing new values 
      uint8_t AdressInAddressTranslation = (_nrOfOnes - 1)/8;

      //write the new address translation value at the new location in buffer
      _ReadWriteBuffer[AdressInAddressTranslation] <<= 1;

      //Write the new EEPROM value at the new location in the buffer.
      _nrOfOnes--; 
      _ReadWriteBuffer[_nrOfOnes] = val;

      //Write the buffer to the underlying flash storage. 
      // writeFlashBytes(_addressFLASH, _ReadWriteBuffer, _Flash_Size_Per_EEPROM_Byte);

      //Write actual value part of the buffer to flash   
      byte tempBuffer[2];
      _nrOfOnes &= ~(0x1); //align address with 2 byte (uint16_t) for write to flash for 32bit STM32 MCU
      memcpy(&tempBuffer, &_ReadWriteBuffer[_nrOfOnes], sizeof(uint16_t));
      writeFlashBytes(_addressFLASH +_nrOfOnes, tempBuffer, sizeof(uint16_t));

      //Write address translation part of the buffer to flash
      AdressInAddressTranslation &= ~(0x1); //align address with 2 byte for write to flash for 32bit STM32 MCU
      memcpy(&tempBuffer, &_ReadWriteBuffer[AdressInAddressTranslation], sizeof(uint16_t));
      writeFlashBytes(_addressFLASH+AdressInAddressTranslation, tempBuffer, sizeof(uint16_t));
      return 1;
    }  
  return 0;
}

int8_t FLASH_EEPROM_BaseClass::update(uint16_t addressEEPROM, uint8_t val){
  return write(addressEEPROM, val);
}

int16_t FLASH_EEPROM_BaseClass::clear(){
      uint32_t i;
      for(i=0; i< _config.Flash_Sectors_Used; i++ ){
          eraseFlashSector(i*_config.Flash_Sector_Size, _config.Flash_Sector_Size);
          writeMagicNumbers(i);
      }
      return i;
}

uint16_t FLASH_EEPROM_BaseClass::length(){ return _EEPROM_Emulation_Size; }


bool FLASH_EEPROM_BaseClass::checkForMagicNumbers(){
      bool magicnumbers = true;
      for(uint32_t i=0; i< _config.Flash_Sectors_Used; i++ ){
          readFlashBytes(i*_config.Flash_Sector_Size, _ReadWriteBuffer, _Flash_Size_Per_EEPROM_Byte);
          if((_ReadWriteBuffer[0] != MAGICNUMBER1) | (_ReadWriteBuffer[1] != MAGICNUMBER2) | (_ReadWriteBuffer[2] != MAGICNUMBER3) | (_ReadWriteBuffer[3] != EEPROM_VERSION)){magicnumbers=false;}
      }
      return magicnumbers;
}

int8_t FLASH_EEPROM_BaseClass::writeMagicNumbers(uint32_t sector){ 
    _ReadWriteBuffer[0] = MAGICNUMBER1;
    _ReadWriteBuffer[1] = MAGICNUMBER2;
    _ReadWriteBuffer[2] = MAGICNUMBER3;
    _ReadWriteBuffer[3] = EEPROM_VERSION;
    writeFlashBytes(sector*_config.Flash_Sector_Size, _ReadWriteBuffer, MAGICNUMBER_OFFSET); 
  return true;
}

uint16_t FLASH_EEPROM_BaseClass::count(byte* buffer, uint32_t length){
  byte tempBuffer[length];
  memcpy(&tempBuffer, buffer, length);
  uint16_t count = _Flash_Size_Per_EEPROM_Byte; //It is faster to count the zeroes
  for(int8_t j=(length-1); j >= 0; j--)
  {
    if (tempBuffer[j] == 0) { count -= 8; } //Skip 8 shifts
    else if(tempBuffer[j] == 255) { break; }//Next bytes are 0xFF
    else
    {
      while ((tempBuffer[j] & 0x01) == 0)
      {
        tempBuffer[j] >>= 1;
        count--;
      }
    }
  }
  return count;
}

int8_t FLASH_EEPROM_BaseClass::readFlashBytes(uint32_t address __attribute__((__unused__)), byte* buffer __attribute__((__unused__)), uint32_t length __attribute__((__unused__))){return -1;}
int8_t FLASH_EEPROM_BaseClass::writeFlashBytes(uint32_t address __attribute__((__unused__)), byte* buffer __attribute__((__unused__)), uint32_t length __attribute__((__unused__))){return -1;}
int8_t FLASH_EEPROM_BaseClass::eraseFlashSector(uint32_t address __attribute__((__unused__)), uint32_t length __attribute__((__unused__))){return -1;}

#endif

#if defined(ARDUINO_ARCH_STM32)

SPI_EEPROM_Class::SPI_EEPROM_Class(EEPROM_Emulation_Config EmulationConfig, Flash_SPI_Config SPIConfig):FLASH_EEPROM_BaseClass(EmulationConfig)
{
  _configSPI = SPIConfig;
}

byte SPI_EEPROM_Class::read(uint16_t addressEEPROM){
    //Check if emulated EEPROM is available if not yet start it first.
    if(!_EmulatedEEPROMAvailable){ 
      SPISettings settings(22500000, MSBFIRST, SPI_MODE0); //22.5Mhz is highest it could get with this. But should be ~45Mhz :-(. 
      _configSPI.SPIport.beginTransaction(settings);
      begin(_configSPI.SPIport, _configSPI.pinChipSelect);
    }

    return FLASH_EEPROM_BaseClass::read(addressEEPROM);
}

int8_t SPI_EEPROM_Class::begin(SPIClass &_spi, uint8_t pinSPIFlash_CS=6){
    pinMode(pinSPIFlash_CS, OUTPUT);
    bool flashavailable;
    flashavailable = winbondSPIFlash.begin(winbondFlashClass::partNumber::autoDetect, _spi, pinSPIFlash_CS);
    return FLASH_EEPROM_BaseClass::initialize(flashavailable);
}    

int8_t SPI_EEPROM_Class::readFlashBytes(uint32_t address, byte *buf, uint32_t length){
  while(winbondSPIFlash.busy());
  return winbondSPIFlash.read(address+_config.EEPROM_Flash_BaseAddress, buf, length);
}

int8_t SPI_EEPROM_Class::writeFlashBytes(uint32_t address, byte *buf, uint32_t length){
  winbondSPIFlash.setWriteEnable(true);
  winbondSPIFlash.writePage(address+_config.EEPROM_Flash_BaseAddress, buf, length);
  while(winbondSPIFlash.busy());
  return 0;
}

int8_t SPI_EEPROM_Class::eraseFlashSector(uint32_t address, uint32_t length){
  winbondSPIFlash.setWriteEnable(true);
  winbondSPIFlash.eraseSector(address+_config.EEPROM_Flash_BaseAddress);
  while(winbondSPIFlash.busy());
  return 0;
}

#endif

#if defined(STM32F4)

//Look in the datasheet for more information about flash sectors and sizes
//This is the correct sector allocation for the STM32F407 all types
#define ADDR_FLASH_SECTOR_0     ((uint32_t)0x08000000) /* Base address of Sector 0, 16 Kbytes */
#define ADDR_FLASH_SECTOR_1     ((uint32_t)0x08004000) /* Base address of Sector 1, 16 Kbytes */
#define ADDR_FLASH_SECTOR_2     ((uint32_t)0x08008000) /* Base address of Sector 2, 16 Kbytes */
#define ADDR_FLASH_SECTOR_3     ((uint32_t)0x0800C000) /* Base address of Sector 3, 16 Kbytes */
#define ADDR_FLASH_SECTOR_4     ((uint32_t)0x08010000) /* Base address of Sector 4, 64 Kbytes */
#define ADDR_FLASH_SECTOR_5     ((uint32_t)0x08020000) /* Base address of Sector 5, 128 Kbytes */
#define ADDR_FLASH_SECTOR_6     ((uint32_t)0x08040000) /* Base address of Sector 6, 128 Kbytes */
#define ADDR_FLASH_SECTOR_7     ((uint32_t)0x08060000) /* Base address of Sector 7, 128 Kbytes */
#define ADDR_FLASH_SECTOR_8     ((uint32_t)0x08080000) /* Base address of Sector 8, 128 Kbytes */
#define ADDR_FLASH_SECTOR_9     ((uint32_t)0x080A0000) /* Base address of Sector 9, 128 Kbytes */
#define ADDR_FLASH_SECTOR_10    ((uint32_t)0x080C0000) /* Base address of Sector 10, 128 Kbytes */
#define ADDR_FLASH_SECTOR_11    ((uint32_t)0x080E0000) /* Base address of Sector 11, 128 Kbytes */
#define FLASH_END_ADDRESS       ((uint32_t)0x08100000) /* END address of Sector 11, 128 Kbytes */


InternalSTM32F4_EEPROM_Class::InternalSTM32F4_EEPROM_Class(EEPROM_Emulation_Config config) : FLASH_EEPROM_BaseClass(config)
{
  
}

byte InternalSTM32F4_EEPROM_Class::read(uint16_t addressEEPROM){  
  if(!_EmulatedEEPROMAvailable){
      FLASH_EEPROM_BaseClass::initialize(true);
  }
  return FLASH_EEPROM_BaseClass::read(addressEEPROM);
}

int8_t InternalSTM32F4_EEPROM_Class::readFlashBytes(uint32_t address, byte *buf, uint32_t length){
  memcpy(buf, (uint8_t *)(_config.EEPROM_Flash_BaseAddress + address), length);
  return 0;
}

int8_t InternalSTM32F4_EEPROM_Class::writeFlashBytes(uint32_t flashAddress, byte *buf, uint32_t length){
 {
  uint32_t translatedAddress = flashAddress+_config.EEPROM_Flash_BaseAddress;
  uint16_t data = 0;
  uint32_t offset = 0;
  uint32_t countaddress = translatedAddress; 

  //Clear any flash errors before try writing to flash to prevent write failures.
  if(__HAL_FLASH_GET_FLAG(FLASH_FLAG_WRPERR) != RESET) __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_WRPERR);
  if(__HAL_FLASH_GET_FLAG(FLASH_FLAG_PGAERR) != RESET) __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_PGAERR);
  if(__HAL_FLASH_GET_FLAG(FLASH_FLAG_PGPERR) != RESET) __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_PGPERR);
  if(__HAL_FLASH_GET_FLAG(FLASH_FLAG_PGSERR) != RESET) __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_PGSERR);
  if(__HAL_FLASH_GET_FLAG(FLASH_FLAG_OPERR ) != RESET) __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_OPERR);
  
  HAL_FLASH_Unlock();
  while (countaddress < translatedAddress + length) {
      memcpy(&data, buf + offset, sizeof(uint16_t));
      if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, countaddress, data) == HAL_OK) {
        countaddress += 2;
        offset += 2;
      } else {
        countaddress = translatedAddress + length + 1;
      }
    }
  }
  HAL_FLASH_Lock();
  return 0;
}

int8_t InternalSTM32F4_EEPROM_Class::eraseFlashSector(uint32_t address, uint32_t length){
  FLASH_EraseInitTypeDef EraseInitStruct;
  // uint32_t offset = 0;
  uint32_t realAddress = _config.EEPROM_Flash_BaseAddress+address;
  // uint32_t address_end = FLASH_BASE_ADDRESS + E2END;
  bool EraseSucceed=false;
  uint32_t SectorError = 0;
  uint32_t _Sector = 11;

  //Look in the datasheet for more information about flash sectors and sizes
  //This is the correct sector allocation for the STM32F407 all types
  if((realAddress < ADDR_FLASH_SECTOR_1) && (realAddress >= ADDR_FLASH_SECTOR_0)){_Sector = 0;}
  if((realAddress < ADDR_FLASH_SECTOR_2) && (realAddress >= ADDR_FLASH_SECTOR_1)){_Sector = 1;}
  if((realAddress < ADDR_FLASH_SECTOR_3) && (realAddress >= ADDR_FLASH_SECTOR_2)){_Sector = 2;}
  if((realAddress < ADDR_FLASH_SECTOR_4) && (realAddress >= ADDR_FLASH_SECTOR_3)){_Sector = 3;}
  if((realAddress < ADDR_FLASH_SECTOR_5) && (realAddress >= ADDR_FLASH_SECTOR_4)){_Sector = 4;}
  if((realAddress < ADDR_FLASH_SECTOR_6) && (realAddress >= ADDR_FLASH_SECTOR_5)){_Sector = 5;}
  if((realAddress < ADDR_FLASH_SECTOR_7) && (realAddress >= ADDR_FLASH_SECTOR_6)){_Sector = 6;}
  if((realAddress < ADDR_FLASH_SECTOR_8) && (realAddress >= ADDR_FLASH_SECTOR_7)){_Sector = 7;}
  if((realAddress < ADDR_FLASH_SECTOR_9) && (realAddress >= ADDR_FLASH_SECTOR_8)){_Sector = 8;}
  if((realAddress < ADDR_FLASH_SECTOR_10) && (realAddress >= ADDR_FLASH_SECTOR_9)){_Sector = 9;}
  if((realAddress < ADDR_FLASH_SECTOR_11) && (realAddress >= ADDR_FLASH_SECTOR_10)){_Sector = 10;}
  if((realAddress < FLASH_END_ADDRESS) && (realAddress >= ADDR_FLASH_SECTOR_11)){_Sector = 11;}


  EraseInitStruct.TypeErase = FLASH_TYPEERASE_SECTORS;
  EraseInitStruct.VoltageRange = FLASH_VOLTAGE_RANGE_3;
  EraseInitStruct.Sector = _Sector;
  EraseInitStruct.NbSectors = 1;

  HAL_FLASH_Unlock();
  if (HAL_FLASHEx_Erase(&EraseInitStruct, &SectorError) == HAL_OK){EraseSucceed=true;}
  HAL_FLASH_Lock();
  return EraseSucceed;
}
#endif


#if defined(STM32F7xx)
  #if defined(DUAL_BANK)
    #define ADDR_FLASH_SECTOR_0     ((uint32_t)0x08000000) /* Base address of Sector 0, 16 Kbytes */
    #define ADDR_FLASH_SECTOR_1     ((uint32_t)0x08004000) /* Base address of Sector 1, 16 Kbytes */
    #define ADDR_FLASH_SECTOR_2     ((uint32_t)0x08008000) /* Base address of Sector 2, 16 Kbytes */
    #define ADDR_FLASH_SECTOR_3     ((uint32_t)0x0800C000) /* Base address of Sector 3, 16 Kbytes */
    #define ADDR_FLASH_SECTOR_4     ((uint32_t)0x08010000) /* Base address of Sector 4, 64 Kbytes */
    #define ADDR_FLASH_SECTOR_5     ((uint32_t)0x08020000) /* Base address of Sector 5, 128 Kbytes */
    #define ADDR_FLASH_SECTOR_6     ((uint32_t)0x08040000) /* Base address of Sector 6, 128 Kbytes */
    #define ADDR_FLASH_SECTOR_7     ((uint32_t)0x08060000) /* Base address of Sector 7, 128 Kbytes */
    #define ADDR_FLASH_SECTOR_8     ((uint32_t)0x08080000) /* Base address of Sector 8, 128 Kbytes */
    #define ADDR_FLASH_SECTOR_9     ((uint32_t)0x080A0000) /* Base address of Sector 9, 128 Kbytes */
    #define ADDR_FLASH_SECTOR_10    ((uint32_t)0x080C0000) /* Base address of Sector 10, 128 Kbytes */
    #define ADDR_FLASH_SECTOR_11    ((uint32_t)0x080E0000) /* Base address of Sector 11, 128 Kbytes */
    #define ADDR_FLASH_SECTOR_12    ((uint32_t)0x08100000) /* Base address of Sector 12, 16 Kbytes */
    #define ADDR_FLASH_SECTOR_13    ((uint32_t)0x08104000) /* Base address of Sector 13, 16 Kbytes */
    #define ADDR_FLASH_SECTOR_14    ((uint32_t)0x08108000) /* Base address of Sector 14, 16 Kbytes */
    #define ADDR_FLASH_SECTOR_15    ((uint32_t)0x0810C000) /* Base address of Sector 15, 16 Kbytes */
    #define ADDR_FLASH_SECTOR_16    ((uint32_t)0x08110000) /* Base address of Sector 16, 64 Kbytes */
    #define ADDR_FLASH_SECTOR_17    ((uint32_t)0x08120000) /* Base address of Sector 17, 128 Kbytes */
    #define ADDR_FLASH_SECTOR_18    ((uint32_t)0x08140000) /* Base address of Sector 18, 128 Kbytes */
    #define ADDR_FLASH_SECTOR_19    ((uint32_t)0x08160000) /* Base address of Sector 19, 128 Kbytes */
    #define ADDR_FLASH_SECTOR_20    ((uint32_t)0x08180000) /* Base address of Sector 20, 128 Kbytes */
    #define ADDR_FLASH_SECTOR_21    ((uint32_t)0x081A0000) /* Base address of Sector 21, 128 Kbytes */
    #define ADDR_FLASH_SECTOR_22    ((uint32_t)0x081C0000) /* Base address of Sector 22, 128 Kbytes */
    #define ADDR_FLASH_SECTOR_23    ((uint32_t)0x081E0000) /* Base address of Sector 23, 128 Kbytes */
  #else
    #define ADDR_FLASH_SECTOR_0     ((uint32_t)0x08000000) /* Base address of Sector 0, 32 Kbytes */
    #define ADDR_FLASH_SECTOR_1     ((uint32_t)0x08008000) /* Base address of Sector 1, 32 Kbytes */
    #define ADDR_FLASH_SECTOR_2     ((uint32_t)0x08010000) /* Base address of Sector 2, 32 Kbytes */
    #define ADDR_FLASH_SECTOR_3     ((uint32_t)0x08018000) /* Base address of Sector 3, 32 Kbytes */
    #define ADDR_FLASH_SECTOR_4     ((uint32_t)0x08020000) /* Base address of Sector 4, 128 Kbytes */
    #define ADDR_FLASH_SECTOR_5     ((uint32_t)0x08040000) /* Base address of Sector 5, 256 Kbytes */
    #define ADDR_FLASH_SECTOR_6     ((uint32_t)0x08080000) /* Base address of Sector 6, 256 Kbytes */
    #define ADDR_FLASH_SECTOR_7     ((uint32_t)0x080C0000) /* Base address of Sector 7, 256 Kbytes */
    #define ADDR_FLASH_SECTOR_8     ((uint32_t)0x08100000) /* Base address of Sector 8, 256 Kbytes */
    #define ADDR_FLASH_SECTOR_9     ((uint32_t)0x08140000) /* Base address of Sector 9, 256 Kbytes */
    #define ADDR_FLASH_SECTOR_10    ((uint32_t)0x08180000) /* Base address of Sector 10, 256 Kbytes */
    #define ADDR_FLASH_SECTOR_11    ((uint32_t)0x081C0000) /* Base address of Sector 11, 256 Kbytes */
  #endif /* DUAL_BANK */

InternalSTM32F7_EEPROM_Class::InternalSTM32F7_EEPROM_Class(EEPROM_Emulation_Config config) : FLASH_EEPROM_BaseClass(config)
{

}

byte InternalSTM32F7_EEPROM_Class::read(uint16_t addressEEPROM){  
  if(!_EmulatedEEPROMAvailable){
      FLASH_EEPROM_BaseClass::initialize(true);
  }
  return FLASH_EEPROM_BaseClass::read(addressEEPROM);
}

int8_t InternalSTM32F7_EEPROM_Class::readFlashBytes(uint32_t address, byte *buf, uint32_t length){
  memcpy(buf, (uint8_t *)(_config.EEPROM_Flash_BaseAddress + address), length);
  return 0;
}

int8_t InternalSTM32F7_EEPROM_Class::writeFlashBytes(uint32_t flashAddress, byte *buf, uint32_t length){
 {
  uint32_t translatedAddress = flashAddress+_config.EEPROM_Flash_BaseAddress;
  uint32_t data = 0;
  uint32_t offset = 0;
  uint32_t countaddress = translatedAddress; 
  HAL_FLASH_Unlock();
  while (countaddress < translatedAddress + length) {
      memcpy(&data, buf + offset, sizeof(uint32_t));
      if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, countaddress, data) == HAL_OK) {
        countaddress += 4;
        offset += 4;
      } else {
        countaddress = translatedAddress + length + 1;
      }
    }
  }
  HAL_FLASH_Lock();
  return 0;
}

int8_t InternalSTM32F7_EEPROM_Class::eraseFlashSector(uint32_t address, uint32_t length){
  FLASH_EraseInitTypeDef EraseInitStruct;
  // uint32_t offset = 0;
  uint32_t realAddress = _config.EEPROM_Flash_BaseAddress+address;
  // uint32_t address_end = FLASH_BASE_ADDRESS + E2END;
  bool EraseSucceed=false;
  uint32_t SectorError = 0;
  uint32_t _Sector = 11;

//Look in the datasheet for more information about flash sectors and sizes
//This is the correct sector allocation for the STM32F407 all types

if((realAddress < ADDR_FLASH_SECTOR_1) && (realAddress >= ADDR_FLASH_SECTOR_0)){_Sector = 0;}
if((realAddress < ADDR_FLASH_SECTOR_2) && (realAddress >= ADDR_FLASH_SECTOR_1)){_Sector = 1;}
if((realAddress < ADDR_FLASH_SECTOR_3) && (realAddress >= ADDR_FLASH_SECTOR_2)){_Sector = 2;}
if((realAddress < ADDR_FLASH_SECTOR_4) && (realAddress >= ADDR_FLASH_SECTOR_3)){_Sector = 3;}
if((realAddress < ADDR_FLASH_SECTOR_5) && (realAddress >= ADDR_FLASH_SECTOR_4)){_Sector = 4;}
if((realAddress < ADDR_FLASH_SECTOR_6) && (realAddress >= ADDR_FLASH_SECTOR_5)){_Sector = 5;}
if((realAddress < ADDR_FLASH_SECTOR_7) && (realAddress >= ADDR_FLASH_SECTOR_6)){_Sector = 6;}
if((realAddress < ADDR_FLASH_SECTOR_8) && (realAddress >= ADDR_FLASH_SECTOR_7)){_Sector = 7;}
if((realAddress < ADDR_FLASH_SECTOR_9) && (realAddress >= ADDR_FLASH_SECTOR_8)){_Sector = 8;}
if((realAddress < ADDR_FLASH_SECTOR_10) && (realAddress >= ADDR_FLASH_SECTOR_9)){_Sector = 9;}
if((realAddress < ADDR_FLASH_SECTOR_11) && (realAddress >= ADDR_FLASH_SECTOR_10)){_Sector = 10;}
else /* (Address < FLASH_END_ADDR) && (Address >= ADDR_FLASH_SECTOR_11) */
  {
    {_Sector = 11;}
  }
#if defined(DUAL_BANK)
if((realAddress < ADDR_FLASH_SECTOR_13) && (realAddress >= ADDR_FLASH_SECTOR_12)){_Sector = 12;}
if((realAddress < ADDR_FLASH_SECTOR_14) && (realAddress >= ADDR_FLASH_SECTOR_13)){_Sector = 13;}
if((realAddress < ADDR_FLASH_SECTOR_15) && (realAddress >= ADDR_FLASH_SECTOR_14)){_Sector = 14;}
if((realAddress < ADDR_FLASH_SECTOR_16) && (realAddress >= ADDR_FLASH_SECTOR_15)){_Sector = 15;}
if((realAddress < ADDR_FLASH_SECTOR_17) && (realAddress >= ADDR_FLASH_SECTOR_16)){_Sector = 16;}
if((realAddress < ADDR_FLASH_SECTOR_18) && (realAddress >= ADDR_FLASH_SECTOR_17)){_Sector = 17;}
if((realAddress < ADDR_FLASH_SECTOR_19) && (realAddress >= ADDR_FLASH_SECTOR_18)){_Sector = 18;}
if((realAddress < ADDR_FLASH_SECTOR_20) && (realAddress >= ADDR_FLASH_SECTOR_19)){_Sector = 19;}
if((realAddress < ADDR_FLASH_SECTOR_21) && (realAddress >= ADDR_FLASH_SECTOR_20)){_Sector = 20;}
if((realAddress < ADDR_FLASH_SECTOR_22) && (realAddress >= ADDR_FLASH_SECTOR_21)){_Sector = 21;}
if((realAddress < ADDR_FLASH_SECTOR_23) && (realAddress >= ADDR_FLASH_SECTOR_22)){_Sector = 22;}

else /* (Address < FLASH_END_ADDR) && (Address >= ADDR_FLASH_SECTOR_23) */
  {
    {_Sector = 23;}
  }  

#endif /* DUAL_BANK */ 


  EraseInitStruct.TypeErase = FLASH_TYPEERASE_SECTORS;
  EraseInitStruct.VoltageRange = FLASH_VOLTAGE_RANGE_3;
  EraseInitStruct.Sector = _Sector;
  EraseInitStruct.NbSectors = 1;
  HAL_FLASH_Unlock();
  if (HAL_FLASHEx_Erase(&EraseInitStruct, &SectorError) == HAL_OK){EraseSucceed=true;}
  HAL_FLASH_Lock();
  return EraseSucceed;
}
#endif

#if defined(STM32F1) || defined(STM32F1xx) || defined(STM32F103xB) || defined(STM32F103C8)
#include "stm32f1xx_hal.h"

InternalSTM32F1_EEPROM_Class::InternalSTM32F1_EEPROM_Class(uint32_t flashBaseAddress)
  : _flashBase(flashBaseAddress),
    _initialized(0)
{
}


/*
 * Return the physical Flash address of a page.
 *
 * Layout:
 *
 * block 0:
 *   page 0 -> base + 0x0000
 *   page 1 -> base + 0x0400
 *
 * block 1:
 *   page 0 -> base + 0x0800
 *   page 1 -> base + 0x0C00
 *
 * ...
 *
 * block 7:
 *   page 0 -> base + 0x3800
 *   page 1 -> base + 0x3C00
 */
uint32_t InternalSTM32F1_EEPROM_Class::blockAddress(
    uint8_t block,
    uint8_t page) const
{
  return _flashBase +
         ((uint32_t)block * 2UL + (uint32_t)page) *
         PAGE_SIZE;
}


uint16_t InternalSTM32F1_EEPROM_Class::crc16(
    const uint8_t *data,
    uint16_t length) const
{
  uint16_t crc = 0xFFFFU;

  for (uint16_t i = 0; i < length; ++i)
  {
    crc ^= data[i];

    for (uint8_t bit = 0; bit < 8U; ++bit)
    {
      if (crc & 1U)
      {
        crc = (uint16_t)((crc >> 1U) ^ 0xA001U);
      }
      else
      {
        crc >>= 1U;
      }
    }
  }

  return crc;
}


bool InternalSTM32F1_EEPROM_Class::pageValid(
    uint8_t block,
    uint8_t page) const
{
  const uint32_t address = blockAddress(block, page);

  const PageHeader *header =
      reinterpret_cast<const PageHeader *>(address);

  if (header->magic != MAGIC)
  {
    return false;
  }

  if (header->reserved != 0xFFFFU)
  {
    return false;
  }

  const uint8_t *data =
      reinterpret_cast<const uint8_t *>(address + sizeof(PageHeader));

  return crc16(data, BLOCK_SIZE) == header->crc;
}


uint16_t InternalSTM32F1_EEPROM_Class::pageGeneration(
    uint8_t block,
    uint8_t page) const
{
  const PageHeader *header =
      reinterpret_cast<const PageHeader *>(blockAddress(block, page));

  return header->generation;
}


bool InternalSTM32F1_EEPROM_Class::generationIsNewer(
    uint16_t a,
    uint16_t b) const
{
  uint16_t diff = (uint16_t)(a - b);

  return diff != 0U && diff < 0x8000U;
}


uint8_t InternalSTM32F1_EEPROM_Class::activePage(
    uint8_t block) const
{
  const bool page0Valid = pageValid(block, 0U);
  const bool page1Valid = pageValid(block, 1U);

  if (page0Valid && !page1Valid)
  {
    return 0U;
  }

  if (!page0Valid && page1Valid)
  {
    return 1U;
  }

  if (!page0Valid && !page1Valid)
  {
    return 0xFFU;
  }

  const uint16_t generation0 = pageGeneration(block, 0U);
  const uint16_t generation1 = pageGeneration(block, 1U);

  if (generationIsNewer(generation1, generation0))
  {
    return 1U;
  }

  return 0U;
}


void InternalSTM32F1_EEPROM_Class::readBlock(
    uint8_t block,
    uint8_t page,
    uint8_t *buffer)
{
  const uint32_t address =
      blockAddress(block, page) + sizeof(PageHeader);

  memcpy(buffer,
         reinterpret_cast<const void *>(address),
         BLOCK_SIZE);
}


bool InternalSTM32F1_EEPROM_Class::erasePage(
    uint32_t address)
{
  FLASH_EraseInitTypeDef eraseInit = {};
  uint32_t pageError = 0U;

  eraseInit.TypeErase = FLASH_TYPEERASE_PAGES;
  eraseInit.PageAddress = address;
  eraseInit.NbPages = 1U;

#if defined(FLASH_BANK_1)
  eraseInit.Banks = FLASH_BANK_1;
#endif

  HAL_FLASH_Unlock();

  /*
   * Clear any previous error state.
   */
#if defined(FLASH_FLAG_WRPERR)
  __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_WRPERR);
#endif

#if defined(FLASH_FLAG_PGERR)
  __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_PGERR);
#endif

#if defined(FLASH_FLAG_EOP)
  __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_EOP);
#endif

  HAL_StatusTypeDef status =
      HAL_FLASHEx_Erase(&eraseInit, &pageError);

  HAL_FLASH_Lock();

  return status == HAL_OK && pageError == 0U;
}


bool InternalSTM32F1_EEPROM_Class::programHalfWord(
    uint32_t address,
    uint16_t value)
{
  HAL_StatusTypeDef status;

  HAL_FLASH_Unlock();

  status =
      HAL_FLASH_Program(
          FLASH_TYPEPROGRAM_HALFWORD,
          address,
          value);

  HAL_FLASH_Lock();

  return status == HAL_OK;
}


bool InternalSTM32F1_EEPROM_Class::writeBlock(
    uint8_t block,
    uint8_t page,
    uint16_t generation,
    const uint8_t *buffer)
{
  const uint32_t address = blockAddress(block, page);

  /*
   * Start with an erased page.
   */
  if (!erasePage(address))
  {
    return false;
  }

  /*
   * Write the data area first.
   *
   * The F103 Flash programming granularity is 16 bits.
   */
  for (uint16_t offset = 0U;
       offset < BLOCK_SIZE;
       offset += 2U)
  {
    uint16_t value =
        (uint16_t)buffer[offset] |
        ((uint16_t)buffer[offset + 1U] << 8U);

    if (!programHalfWord(
            address + sizeof(PageHeader) + offset,
            value))
    {
      return false;
    }
  }

  /*
   * Header is written LAST.
   *
   * If power is lost while the data is being written,
   * the page remains invalid and the previous page remains
   * available.
   */
  const uint16_t crc =
      crc16(buffer, BLOCK_SIZE);

  if (!programHalfWord(
          address + 2U,
          generation))
  {
    return false;
  }

  if (!programHalfWord(
          address + 4U,
          crc))
  {
    return false;
  }

  /*
   * reserved remains erased (0xFFFF).
   *
   * MAGIC is the final write.
   */
  if (!programHalfWord(
          address,
          MAGIC))
  {
    return false;
  }

  return pageValid(block, page);
}


bool InternalSTM32F1_EEPROM_Class::initialiseBlock(
    uint8_t block)
{
  memset(_buffer, 0xFF, sizeof(_buffer));

  /*
   * Create a valid initial page containing all 0xFF.
   */
  return writeBlock(
      block,
      0U,
      0U,
      _buffer);
}


void InternalSTM32F1_EEPROM_Class::initialize(void)
{
  if (_initialized)
  {
    return;
  }

  for (uint8_t block = 0U;
       block < BLOCK_COUNT;
       ++block)
  {
    const uint8_t active = activePage(block);

    if (active == 0xFFU)
    {
      if (!initialiseBlock(block))
      {
        return;
      }
    }
  }

  _initialized = 1U;
}


byte InternalSTM32F1_EEPROM_Class::read(
    uint16_t address)
{
  initialize();

  if (address >= EEPROM_SIZE)
  {
    return 0xFFU;
  }

  const uint8_t block =
      (uint8_t)(address / BLOCK_SIZE);

  const uint16_t offset =
      address % BLOCK_SIZE;

  const uint8_t page =
      activePage(block);

  if (page == 0xFFU)
  {
    return 0xFFU;
  }

  const uint32_t flashAddress =
      blockAddress(block, page) +
      sizeof(PageHeader) +
      offset;

  return *reinterpret_cast<const uint8_t *>(flashAddress);
}


bool InternalSTM32F1_EEPROM_Class::updateBlock(
    uint8_t block)
{
  const uint8_t oldPage =
      activePage(block);

  if (oldPage == 0xFFU)
  {
    return initialiseBlock(block);
  }

  const uint8_t newPage =
      oldPage ^ 1U;

  uint16_t generation =
      pageGeneration(block, oldPage);

  generation++;

  /*
   * _buffer already contains the modified complete block.
   */
  return writeBlock(
      block,
      newPage,
      generation,
      _buffer);
}


int8_t InternalSTM32F1_EEPROM_Class::write(
    uint16_t address,
    byte value)
{
  initialize();

  if (address >= EEPROM_SIZE)
  {
    return -1;
  }

  const byte oldValue = read(address);

  if (oldValue == value)
  {
    return 0;
  }

  const uint8_t block =
      (uint8_t)(address / BLOCK_SIZE);

  const uint16_t offset =
      address % BLOCK_SIZE;

  const uint8_t oldPage =
      activePage(block);

  if (oldPage == 0xFFU)
  {
    memset(_buffer, 0xFF, sizeof(_buffer));
  }
  else
  {
    readBlock(block, oldPage, _buffer);
  }

  _buffer[offset] = value;

  if (!updateBlock(block))
  {
    return -1;
  }

  return 1;
}


int8_t InternalSTM32F1_EEPROM_Class::update(
    uint16_t address,
    byte value)
{
  return write(address, value);
}


uint16_t InternalSTM32F1_EEPROM_Class::length(void)
{
  return EEPROM_SIZE;
}

#endif /* STM32F1 */