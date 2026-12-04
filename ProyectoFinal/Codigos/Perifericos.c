#include "xparameters.h"
#include "xgpio.h"
#include "xil_io.h"
#include "sleep.h"
#include "Perifericos.h"

// Direcciones base y registros del AXI GPIO 0
#define GPIO_BASE          XPAR_XGPIO_0_BASEADDR
#define GPIO1_DATA         0x00   // Canal 1 (Pmod JD): Teclado 4x4
#define GPIO1_TRI          0x04
#define GPIO2_DATA         0x08   // Canal 2 (Pmod JC): Buzzer (bit 0) y Piezo (bit 1)
#define GPIO2_TRI          0x0C

#define PIN_BUZZER         0x01   // Pin 1 JC (V15) -> GPIO2_0_tri_io[0]
#define PIN_PIEZO          0x02   // Pin 2 JC (W15) -> GPIO2_0_tri_io[1] (entrada)

// Direcciones base y registros del AXI Timer 0 -> salida pwm0_0 en Pin 3 JC (T11)
#define TMR_BASE           XPAR_AXI_TIMER_0_BASEADDR
#define TCSR0              0x00
#define TLR0               0x04
#define TCSR1              0x10
#define TLR1               0x14

// Reloj real FCLK_CLK0 en el Block Design (50 MHz)
#define TMR_CLK_HZ         50000000u

XGpio Perifericos;

int Conexion_perifericos(void) {
    int status = XGpio_Initialize(&Perifericos, GPIO_BASE);
    if (status != XST_SUCCESS) {
        return XST_FAILURE;
    }

    // Canal 1 (Teclado): bits 0..3 salidas (filas = 0), bits 4..7 entradas (columnas = 1)
    Xil_Out32(GPIO_BASE + GPIO1_TRI, 0xF0);
    Xil_Out32(GPIO_BASE + GPIO1_DATA, 0x0F);

    // Canal 2 (JC): bit 0 salida (buzzer = 0), bit 1 entrada (piezo = 1)
    Xil_Out32(GPIO_BASE + GPIO2_TRI, PIN_PIEZO);
    Xil_Out32(GPIO_BASE + GPIO2_DATA, 0x00);

    // Pitido corto de confirmacion al arrancar (2500 Hz durante 200 ms)
    Buzzer_Tono(2500, 200);
    return XST_SUCCESS;
}

int Conexion_servo(void) {
    // Barrido de comprobacion al arrancar: cierra y vuelve a abrir
    Angulo_servo(1);
    usleep(600000);
    Angulo_servo(0);
    return XST_SUCCESS;
}

void Angulo_servo(int estado) {
    // Reloj PL = 50 MHz: Periodo = 20 ms (50 Hz) -> 1,000,000 ciclos
    // Abierto = 1.0 ms (50,000 ciclos) | Cerrado = 2.0 ms (100,000 ciclos)
    uint32_t ciclos_periodo = (TMR_CLK_HZ / 50u) - 2u;
    uint32_t ancho_us       = (estado == 1) ? 2000u : 1000u;
    uint32_t ciclos_alto    = ((TMR_CLK_HZ / 1000000u) * ancho_us) - 2u;

    // 1. Apagar ambos timers antes de reconfigurar
    Xil_Out32(TMR_BASE + TCSR0, 0x000);
    Xil_Out32(TMR_BASE + TCSR1, 0x000);

    // 2. Cargar periodo (TLR0) y ancho del pulso alto (TLR1)
    Xil_Out32(TMR_BASE + TLR0, ciclos_periodo);
    Xil_Out32(TMR_BASE + TLR1, ciclos_alto);

    // 3. Transferir TLR -> TCR (LOAD0=1, PWMA0=1, ARHT0=1, GENT0=1, UDT0=1 -> 0x236)
    Xil_Out32(TMR_BASE + TCSR0, 0x236);
    Xil_Out32(TMR_BASE + TCSR1, 0x236);

    // 4. Arrancar ambos contadores sincronizados (TCSR1 sin ENALL = 0x296, TCSR0 con ENALL = 0x696)
    Xil_Out32(TMR_BASE + TCSR1, 0x296);
    Xil_Out32(TMR_BASE + TCSR0, 0x696);
}

char Teclado(void) {
    const uint8_t mascara_filas[4] = {0x0E, 0x0D, 0x0B, 0x07};
    const char mapa[4][4] = {
        {'1', '2', '3', 'A'},
        {'4', '5', '6', 'B'},
        {'7', '8', '9', 'C'},
        {'*', '0', '#', 'D'}
    };

    for (int f = 0; f < 4; f++) {
        Xil_Out32(GPIO_BASE + GPIO1_DATA, mascara_filas[f]);
        usleep(10);

        uint8_t columnas = Xil_In32(GPIO_BASE + GPIO1_DATA) & 0xF0;
        if (columnas != 0xF0) {
            usleep(20000);
            while ((Xil_In32(GPIO_BASE + GPIO1_DATA) & 0xF0) != 0xF0) {}
            Xil_Out32(GPIO_BASE + GPIO1_DATA, 0x0F);
            if (columnas == 0xE0) return mapa[f][0];
            if (columnas == 0xD0) return mapa[f][1];
            if (columnas == 0xB0) return mapa[f][2];
            if (columnas == 0x70) return mapa[f][3];
        }
    }
    return '\0';
}

int Leer_Piezo(void) {
    return ((Xil_In32(GPIO_BASE + GPIO2_DATA) & PIN_PIEZO) == PIN_PIEZO) ? 1 : 0;
}

void Buzzer_Tono(int frecuencia_hz, int duracion_ms) {
    if (frecuencia_hz <= 0 || duracion_ms <= 0) return;

    int medio_periodo_us = 500000 / frecuencia_hz;
    long ciclos = ((long)frecuencia_hz * duracion_ms) / 1000;

    for (long i = 0; i < ciclos; i++) {
        Xil_Out32(GPIO_BASE + GPIO2_DATA, PIN_BUZZER);
        usleep(medio_periodo_us);
        Xil_Out32(GPIO_BASE + GPIO2_DATA, 0x00);
        usleep(medio_periodo_us);
    }
}