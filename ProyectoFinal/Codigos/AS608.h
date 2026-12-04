#ifndef AS608_H
#define AS608_H

#include <stdint.h>

// Codigos de respuesta del AS608
#define AS608_OK            0x00
#define AS608_NO_DEDO       0x02
#define AS608_NO_COINCIDE   0x09

// Codigos propios (no los manda el sensor)
#define AS608_TIMEOUT       0xFF   // el sensor no respondio a tiempo
#define AS608_ERR_FORMATO   0xFE   // llego una respuesta que no empieza con EF 01

int Inicializar_Sensor(void);
uint8_t PS_GetImage(void);
uint8_t PS_GenChar(uint8_t bufferID);
uint8_t PS_RegModel(void);
uint8_t PS_StoreChar(uint8_t bufferID, uint16_t locationID);
uint8_t PS_Search(uint8_t bufferID, uint16_t startPage, uint16_t pageNum, uint16_t *id_encontrado);
uint8_t PS_DeletChar(uint16_t pageID, uint16_t num_a_borrar);
uint8_t PS_ValidTemplateNum(uint16_t *cantidad);
uint8_t PS_Empty(void);

#endif