#ifndef PERIFERICOS_H
#define PERIFERICOS_H

int Conexion_perifericos(void);
char Teclado(void);
int Leer_Piezo(void);
void Buzzer_Tono(int frecuencia_hz, int duracion_ms);
int Conexion_servo(void);
void Angulo_servo(int estado);
#endif