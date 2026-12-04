#include <stdint.h>
#include <stddef.h>
#include "xparameters.h"
#include "xil_io.h"
#include "sleep.h"
#include "AS608.h"

#define FP_UART      XPAR_AXI_UARTLITE_0_BASEADDR
#define UL_RX_FIFO   0x00// Posicion de memoria para el Reviver
#define UL_TX_FIFO   0x04// Posicion de memoria para el Transmitet
#define UL_STAT      0x08// Posicion de memoria para el "semaforo" que nos indica como va el proceso
#define UL_CTRL      0x0C// Posicion de memoria para el Reset
#define UL_RX_VALID  0x01// Bit que revisa si llego algo
#define UL_TX_FULL   0x08// Bit que revisa si el transmisor esta lleno

int Inicializar_Sensor(void) {
    Xil_Out32(FP_UART + UL_CTRL, 0x03); // Reset TX y RX FIFOs
    return 0;
}

static void uart_flush_rx(void) {
    while (Xil_In32(FP_UART + UL_STAT) & UL_RX_VALID) //Borramos la basura que tiene el rx
        (void)Xil_In32(FP_UART + UL_RX_FIFO);
}

static void uart_tx(uint8_t b) {
    while (Xil_In32(FP_UART + UL_STAT) & UL_TX_FULL) {} //Mandamos byte por byte 
    Xil_Out32(FP_UART + UL_TX_FIFO, b);
}

static int uart_rx(uint8_t *b, int timeout_ms) {
    int intentos = timeout_ms * 100;
    while (!(Xil_In32(FP_UART + UL_STAT) & UL_RX_VALID)) {//Esperamos para recibiendo la informacion
        if (--intentos <= 0) return 0;
        usleep(10);
    }
    *b = (uint8_t)Xil_In32(FP_UART + UL_RX_FIFO);
    return 1;
}

static uint8_t fp_comando(const uint8_t *datos, uint16_t n, uint8_t *resp, uint16_t *n_resp) { //Programa cada comando
    uint16_t len = n + 2;
    uint16_t suma = 0x01 + (len >> 8) + (len & 0xFF);
    uint8_t b, tipo, hi, lo;
    uint16_t i, lr;

    uart_flush_rx();

    uart_tx(0xEF); //Encabezado
    uart_tx(0x01);//Encabezado  
    for (i = 0; i < 4; i++) uart_tx(0xFF); // Direccion por defecto del sensor
    uart_tx(0x01);// Paquete de comando
    uart_tx((uint8_t)(len >> 8)); //Longitud del paquete parte 1
    uart_tx((uint8_t)(len & 0xFF)); //Longitud del paquete parte 1
    for (i = 0; i < n; i++) {
        uart_tx(datos[i]);
        suma += datos[i];
    }
    uart_tx((uint8_t)(suma >> 8));//Primera parte del Check sum
    uart_tx((uint8_t)(suma & 0xFF));//Segunda parte del Check sum

    do {
        if (!uart_rx(&b, 1500)) return 0xFF; //Revisamos que el codigo de bytes sea correcto 0xEF
    } while (b != 0xEF);
    if (!uart_rx(&b, 200) || b != 0x01) return 0xFE; // Revisamos que el codigo de bytes sea correcto 0x01

    for (i = 0; i < 4; i++)
        if (!uart_rx(&b, 200)) return 0xFF; // Revisamos el chip address

    if (!uart_rx(&tipo, 200)) return 0xFF; // Revisamos la bandera 
    if (!uart_rx(&hi, 200))   return 0xFF; //Resisamos la longitud alta
    if (!uart_rx(&lo, 200))   return 0xFF; // Revisamos la longitud baja 

    lr = ((uint16_t)hi << 8) | lo; //Reconstruimos toda la longitud
    if (lr < 3 || lr > 18) return 0xFE;  // Revisamos si la longitus esta dentro de los parametros 

    // Leer exactamente la longitud que indica el sensor
    for (i = 0; i < (uint16_t)(lr - 2); i++) {
        if (!uart_rx(&b, 200)) return 0xFF;
        if (resp && i < 16) resp[i] = b;
    }
    // Leer los 2 bytes de checksum
    if (!uart_rx(&hi, 200) || !uart_rx(&lo, 200)) return 0xFF;

    if (n_resp) *n_resp = lr - 2; //Tamaño del arreglo de respesta
    return resp ? resp[0] : 0xFF; //Codigo de confirmacion si no aborta
}

uint8_t PS_GetImage(void) {
    const uint8_t d[] = { 0x01 };
    uint8_t r[16];
    return fp_comando(d, 1, r, NULL);
}

uint8_t PS_GenChar(uint8_t bufferID) {
    const uint8_t d[] = { 0x02, bufferID };
    uint8_t r[16];
    return fp_comando(d, 2, r, NULL);
}

uint8_t PS_RegModel(void) {
    const uint8_t d[] = { 0x05 };
    uint8_t r[16];
    return fp_comando(d, 1, r, NULL);
}

uint8_t PS_StoreChar(uint8_t bufferID, uint16_t locationID) {
    const uint8_t d[] = { 0x06, bufferID, (uint8_t)(locationID >> 8), (uint8_t)(locationID & 0xFF) };
    uint8_t r[16];
    return fp_comando(d, 4, r, NULL);
}

uint8_t PS_Search(uint8_t bufferID, uint16_t startPage, uint16_t pageNum, uint16_t *id_encontrado) {
    const uint8_t d[] = {
        0x1B, bufferID,
        (uint8_t)(startPage >> 8), (uint8_t)(startPage & 0xFF),
        (uint8_t)(pageNum >> 8),   (uint8_t)(pageNum & 0xFF)
    };
    uint8_t r[16] = {0};
    uint16_t nr = 0;
    uint8_t rc = fp_comando(d, 6, r, &nr);
    if (rc == 0x00 && nr >= 3 && id_encontrado != NULL) {
        *id_encontrado = ((uint16_t)r[1] << 8) | r[2];
    }
    return rc;
}

uint8_t PS_ValidTemplateNum(uint16_t *cantidad) {
    const uint8_t d[] = { 0x1D };
    uint8_t r[16] = {0};
    uint16_t nr = 0;
    uint8_t rc = fp_comando(d, 1, r, &nr);
    if (rc == 0x00 && nr >= 3 && cantidad != NULL) {
        *cantidad = ((uint16_t)r[1] << 8) | r[2];
    }
    return rc;
}

uint8_t PS_DeletChar(uint16_t pageID, uint16_t num_a_borrar) {
    const uint8_t d[] = {
        0x0C,
        (uint8_t)(pageID >> 8),       (uint8_t)(pageID & 0xFF),
        (uint8_t)(num_a_borrar >> 8), (uint8_t)(num_a_borrar & 0xFF)
    };
    uint8_t r[16];
    return fp_comando(d, 5, r, NULL);
}

uint8_t PS_Empty(void) {
    const uint8_t d[] = { 0x0D };
    uint8_t r[16];
    return fp_comando(d, 1, r, NULL);
}