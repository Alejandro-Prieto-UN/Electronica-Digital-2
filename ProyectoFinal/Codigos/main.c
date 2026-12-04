#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "xil_printf.h"
#include "sleep.h"
#include "xstatus.h"
#include "AS608.h"
#include "Perifericos.h"

// Tonos diferenciados para el buzzer pasivo
#define TONO_HUELLA_MAL_HZ   2800   // Tono 1: agudo continuo 1.5 s (huella no corresponde al dueno)
#define TONO_PIN_MAL_HZ      2100   // Tono 2: 3 pitidos cortos (PIN incorrecto)
#define TONO_OK_HZ           3200   // Confirmacion breve
#define TONO_ROBO_1_HZ       3400   // Sirena antirrobo tono alto
#define TONO_ROBO_2_HZ       2000   // Sirena antirrobo tono bajo

// Detecta movimiento extrano / forcejeo en el piezo cuando el puesto esta ocupado
void Vigilar_Antirrobo(int ocupado) {
    if (ocupado != 1) return;

    if (Leer_Piezo() == 1) {
        // Verifica durante 250 ms si hay movimiento repetido o sostenido (evita falsas alarmas por un roce)
        int pulsos_movimiento = 0;
        for (int t = 0; t < 25; t++) {
            if (Leer_Piezo() == 1) {
                pulsos_movimiento++;
            }
            usleep(10000); // 10 ms por muestra -> 250 ms total
        }

        if (pulsos_movimiento >= 2) {
            xil_printf("\r\n[!] ALERTA DE ROBO: Movimiento extrano detectado en el piezo!\r\n");
            Angulo_servo(1); // Mantiene el seguro cerrado

            // Tono de alarma de robo en el buzzer pasivo
            for (int i = 0; i < 6; i++) {
                Buzzer_Tono(TONO_ROBO_1_HZ, 220);
                Buzzer_Tono(TONO_ROBO_2_HZ, 220);
            }
            usleep(300000); // Pausa corta para evitar rebote mecanico
        }
    }
}

int Leer_Pin_Teclado(int ocupado) {
    int pin_ingresado = 0;
    int contador = 0;
    char tecla;

    while (contador < 4) {
        Vigilar_Antirrobo(ocupado);

        tecla = Teclado();
        if (tecla >= '0' && tecla <= '9') {
            pin_ingresado = (pin_ingresado * 10) + (tecla - '0');
            contador++;
            xil_printf("%c", tecla);
            usleep(300000);
        }
        usleep(10000);
    }
    xil_printf("\r\n");
    return pin_ingresado;
}

int pin() {
    return rand() % 10000;
}

int main() {
    uint16_t id_encontrado = 0;
    uint16_t huellas_guardadas = 0;

    // Variables de estado del puesto unico del biciparqueadero
    int puesto_ocupado = 0;
    uint16_t id_dueno = 1;
    int pin_dueno = 0;
    int pin_ingresado = 0;

    srand((unsigned int)time(NULL));
    if (Inicializar_Sensor() == XST_SUCCESS &&
        Conexion_perifericos() == XST_SUCCESS &&
        Conexion_servo() == XST_SUCCESS) {

        uint8_t estado_sensor = PS_ValidTemplateNum(&huellas_guardadas);
        if (estado_sensor == 0x00) {
            PS_Empty();
            huellas_guardadas = 0;
            puesto_ocupado = 0;
            xil_printf("Sistema listo. Puesto de biciparqueadero LIBRE.\r\n");
            Buzzer_Tono(2500, 300);
            Angulo_servo(1);
            sleep(1);
            Angulo_servo(0);
        } else {
            xil_printf("El sensor no responde (codigo 0x%02X). Revise TX/RX y 3.3V.\r\n", estado_sensor);
            return -1;
        }
    } else {
        xil_printf("La conexion con perifericos fallo.\r\n");
        return -1;
    }

    while (1) {
        if (puesto_ocupado == 0) {
            xil_printf("\r\n[PUESTO LIBRE] Ponga su huella para parquear su bicicleta (o 'C' para limpiar).\r\n");
        } else {
            xil_printf("\r\n[PUESTO OCUPADO] Vigilancia antirrobo ACTIVA. Ponga la huella del dueno para retirar.\r\n");
        }

        // Espera dedo, tecla 'C' (solo si esta libre) o movimiento extrano en el piezo (si esta ocupado)
        int borrar_todo = 0;
        while (PS_GetImage() != 0x00) {
            Vigilar_Antirrobo(puesto_ocupado);

            if (puesto_ocupado == 0 && Teclado() == 'C') {
                borrar_todo = 1;
                break;
            }
            usleep(20000); // Muestreo rapido (20 ms) para no perder pulsos del piezo
        }

        if (borrar_todo == 1) {
            if (PS_Empty() == 0x00) {
                huellas_guardadas = 0;
                xil_printf("Memoria vaciada con exito.\r\n");
                Buzzer_Tono(TONO_OK_HZ, 150);
            }
            sleep(1);
            continue;
        }

        if (PS_GenChar(0x01) != 0x00) {
            xil_printf("Error leyendo la huella, intente nuevamente.\r\n");
            sleep(1);
            continue;
        }

        // =========================================================================
        // CASO 1: EL PUESTO ESTA OCUPADO -> SOLO SE ACEPTA LA HUELLA DEL DUENO
        // =========================================================================
        if (puesto_ocupado == 1) {
            uint8_t res_busq = PS_Search(0x01, 0, 20, &id_encontrado);

            if (res_busq == 0x00 && id_encontrado == id_dueno) {
                // Huella del dueno reconocida -> pide PIN
                Buzzer_Tono(TONO_OK_HZ, 120);
                xil_printf("Huella del dueno verificada. Ingrese su PIN de 4 digitos:\r\n");
                pin_ingresado = Leer_Pin_Teclado(puesto_ocupado);

                if (pin_ingresado == pin_dueno) {
                    PS_DeletChar(id_dueno, 1);
                    huellas_guardadas = 0;
                    puesto_ocupado = 0;
                    pin_dueno = 0;
                    Angulo_servo(0); // Abre la cerradura y desactiva alarma
                    Buzzer_Tono(TONO_OK_HZ, 200);
                    xil_printf("PIN correcto. Cerradura abierta y puesto LIBRE.\r\n");
                } else {
                    // TONO 2: 3 pitidos intermitentes por PIN incorrecto
                    xil_printf("PIN INCORRECTO. Acceso denegado.\r\n");
                    for (int i = 0; i < 3; i++) {
                        Buzzer_Tono(TONO_PIN_MAL_HZ, 200);
                        usleep(120000);
                    }
                }
            } else {
                // TONO 1: Tono agudo continuo por huella que NO es del dueno
                xil_printf("ALERTA: Esta huella NO corresponde al dueno de la bicicleta.\r\n");
                Buzzer_Tono(TONO_HUELLA_MAL_HZ, 1500);
            }
        }
        // =========================================================================
        // CASO 2: EL PUESTO ESTA LIBRE -> REGISTRA AL NUEVO USUARIO
        // =========================================================================
        else {
            xil_printf("Iniciando registro. Retire su dedo por completo...\r\n");
            while (PS_GetImage() == 0x00) {
                usleep(100000);
            }

            xil_printf("Vuelva a poner el mismo dedo para confirmar.\r\n");
            while (PS_GetImage() != 0x00) {
                usleep(100000);
            }
            PS_GenChar(0x02);

            xil_printf("\r\nColoque la bicicleta en el espacio (esperando sensor piezo)...\r\n");
            int cicla_detectada = 0;
            for (int intentos = 0; intentos < 100000; intentos++) {
                if (Leer_Piezo() == 1) {
                    cicla_detectada = 1;
                    break;
                }
                usleep(100);
            }

            if (cicla_detectada == 1) {
                if (PS_RegModel() == 0x00) {
                    if (PS_StoreChar(0x01, id_dueno) == 0x00) {
                        pin_dueno = pin();
                        huellas_guardadas = 1;
                        puesto_ocupado = 1;
                        Angulo_servo(1); // Cierra la cerradura y activa vigilancia antirrobo
                        Buzzer_Tono(TONO_OK_HZ, 200);
                        xil_printf("Bicicleta asegurada (Puesto OCUPADO).\r\n");
                        xil_printf("Su PIN de retiro es: %04d\r\n", pin_dueno);
                        sleep(1); // Espera 1 s para que no se dispare la alarma al apoyar la bici
                    } else {
                        xil_printf("Error al guardar la huella en memoria.\r\n");
                    }
                } else {
                    xil_printf("Las huellas no coinciden, repita el registro.\r\n");
                    for (int i = 0; i < 2; i++) {
                        Buzzer_Tono(TONO_PIN_MAL_HZ, 150);
                        usleep(100000);
                    }
                }
            } else {
                xil_printf("Tiempo agotado: no se detecto bicicleta en el sensor piezo.\r\n");
            }
        }

        xil_printf("Retire su dedo.\r\n");
        while (PS_GetImage() == 0x00) {
            Vigilar_Antirrobo(puesto_ocupado);
            usleep(50000);
        }
        sleep(1);
    }

    return 0;
}