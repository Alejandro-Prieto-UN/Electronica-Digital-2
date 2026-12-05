#  Biciparqueadero Inteligente en FPGA (Zybo Z7)

**Proyecto Final — Electrónica Digital 2**  
**Autores:** Alejandro Brandon Prieto León, Jhohan Stiven Rodríguez Rodríguez  

---
## Video explicación y funcionamiento del proyecto

https://drive.google.com/file/d/12Jy2Lt9kK7hTrhSKqu7S8rIY2HRhntHk/view?usp=sharing

## Video funcionamiento del proyecto

https://drive.google.com/file/d/1BjIShUYZ_YWh0xGvsbJDtD5IFbIs8q6d/view?usp=sharing

## Descripción del Proyecto

Identificamos una problemática importante al momento de parquear bicicletas en la universidad: aunque existen espacios destinados para ello, estos se encuentran bastante deteriorados o no brindan una protección adecuada para estos medios de transporte. Al investigar con mayor profundidad en la localidad de Teusaquillo —donde se ubica la universidad—, confirmamos que el hurto de bicicletas es una problemática real, respaldada por las siguientes cifras:

- **300 bicicletas** reportadas como robadas anualmente.
- **60% de subregistro** (bicicletas robadas que los usuarios no denuncian).
- La estimación real de hurtos en la localidad de Teusaquillo aumenta significativamente (hasta un **750% proyectado** en el análisis del sector) al tener en cuenta este subregistro.
- En horas pico se evidencia una alta congestión de biciusuarios buscando lugares seguros donde dejar sus bicicletas.

###  Propuesta
Para dar solución a este problema, planteamos el desarrollo de un biciparqueadero inteligente enfocado en prevenir hurtos mediante un modelo de doble verificación (**huella dactilar y PIN de 4 dígitos**), brindando al biciusuario mayor seguridad y tranquilidad. Además, incorporamos un sensor piezoeléctrico para detectar la presencia de la bicicleta, un servomotor que actúa como candado para asegurarla y un buzzer que emite alertas sonoras según las acciones realizadas sobre el sistema.

---

##  Objetivos

### Objetivo General
Desarrollar un prototipo de biciparqueadero inteligente en una FPGA Zybo Z7 que permita retirar la bicicleta únicamente tras validar huella dactilar y PIN, emitiendo alertas ante eventos sospechosos.

### Objetivos Secundarios
1. Conectar el lector AS608, el teclado matricial 4x4, el sensor piezoeléctrico, el actuador, el buzzer y un canal IoT con la Zybo Z7.
2. Implementar una máquina de estados en el procesador ARM (Vitis) integrada con bloques IP en Vivado que gestione registro, autenticación, bloqueo, desbloqueo y error.
3. Activar tonos variables y notificaciones móviles ante vibraciones, cortes o autenticaciones fallidas.

> Para cumplir con la lógica diseñada —que abarca los procesos de detección, doble verificación y vigilancia activa—, utilizamos **5 periféricos** conectados a los puertos PMOD de la FPGA (3 de entrada y 2 de salida), comunicados con el procesador ARM a través de los bloques AXI configurados.

---

##  Lógica Diseñada para el Proyecto

- **Inicio (`slot vacío`):** El candado (servomotor) permanece abierto para que la persona que desee guardar su bicicleta pueda introducirla, mientras que la alarma (buzzer) se mantiene apagada al no haber ningún vehículo en riesgo.

- **Guardar:** El usuario debe haber registrado previamente su huella en el sensor AS608 (primer periférico de entrada). Luego, al ubicar la bicicleta en el espacio, interactúa con el segundo periférico de entrada: el sensor piezoeléctrico, el cual detecta la presencia del vehículo en el slot. Para asegurar la bicicleta, el usuario coloca su dedo en el lector de huella; si esta ya se encuentra registrada en el sistema, el candado se cierra y se asocia dicha huella a ese espacio. Durante este proceso, el sistema genera un **PIN aleatorio de 4 dígitos** que será indispensable posteriormente para retirar la bicicleta. En este estado contemplamos tres posibles escenarios:
  - **Huella errónea en el sensor AS608:** Si una persona despistada o malintencionada coloca su huella en un slot ocupado por otro usuario, el candado no reacciona (permanece cerrado) y se activa un tono específico en el buzzer a modo de advertencia.
  - **Intento de robo:** Si alguien intenta sustraer la bicicleta mediante forcejeo, el movimiento vuelve a estimular el sensor piezoeléctrico, lo que dispara un segundo tono de alarma en el buzzer mientras el candado continúa cerrado.
  - **Regreso del propietario:** El usuario vuelve para retirar su bicicleta.

- **Sacar:** Cuando el usuario regresa por su bicicleta, debe interactuar primero con el sensor de huella AS608. Si el sensor confirma que la huella corresponde al propietario asignado a ese slot, se habilita la doble verificación y se activa el teclado matricial 4x4 para que el usuario digite el PIN generado previamente en el estado *Guardar*.
  - **PIN incorrecto:** El buzzer emite un leve pitido (diferente a una alarma, considerando un posible error humano) y el sistema reinicia el proceso solicitando nuevamente la huella.
  - **PIN correcto:** El candado se abre permitiendo retirar la bicicleta sin que se dispare la alarma del buzzer ante el contacto natural del vehículo con el sensor piezoeléctrico al salir.

De este modo, el sistema retorna al estado inicial (**slot vacío**) para que otro usuario pueda utilizar el espacio y repetir todo el ciclo.

### Máquina de Estados Algorítmica (ASM)

<img width="788" height="949" alt="image" src="https://github.com/user-attachments/assets/3614fabe-d74e-4404-a85e-d20d1532f43d" />



**Convenciones:**
- `SV`: Servomotor.
- `B`: Buzzer (`00` = apagado | `01` = tono de advertencia/error | `10` = tono de alarma por forcejeo).
- `P`: Sensor piezoeléctrico.
- `SH`: Sensor de huella.
- `T`: Teclado matricial (`0` = PIN incorrecto | `1` = PIN correcto).

### Máquina de Estados Finitos (FSM)

<img width="1053" height="932" alt="image" src="https://github.com/user-attachments/assets/5e58342b-2247-4e52-a95a-52b321ca3393" />


> **Aclaración:** En el diagrama de la FSM se observa la variable `slot_usuario = 00000`, la cual representa el valor predeterminado cuando el espacio se encuentra vacío y sin usuario asignado.

---

##  Periféricos

### Periféricos de Entrada
- **Lector biométrico de huella AS608:** Módulo óptico que funciona como el primer filtro de seguridad del sistema, encargándose tanto de registrar las huellas de los usuarios como de validar su identidad al guardar o retirar la bicicleta. Para comunicarse con la FPGA Zybo Z7 emplea el protocolo serial UART configurado a **57600 baudios**. Sus pines principales son `TX` y `RX`, conectados al puerto **PMOD JE** hacia el controlador *AXI Uartlite*. Se alimenta directamente con los 3.3 V proporcionados por la FPGA.
- **Teclado matricial 4x4:** Periférico encargado de permitir al usuario digitar el PIN generado aleatoriamente, actuando como el segundo factor de autenticación después de la huella. Consta de 8 líneas divididas en 4 filas y 4 columnas conectadas al puerto **PMOD JD** (exceptuando los pines de alimentación y GND). Estas líneas se gestionan mediante un canal de 8 bits del bloque *AXI GPIO*, sobre el cual el procesador ARM realiza un barrido constante para identificar la tecla presionada.
- **Sensor piezoeléctrico:** Disco cerámico pasivo que actúa como sensor de presencia y vibración. Al apoyarse la bicicleta sobre él o recibir un golpe, el disco se deforma mecánicamente generando pulsos de voltaje. Debido a que estos picos pueden ser positivos o negativos (según la deformación y orientación) y superar los 3.3 V que toleran los pines de la FPGA, implementamos un circuito de protección y reducción de sensibilidad (evitando falsos disparos por vibraciones mínimas y asegurando que solo detecte el peso real de una bicicleta o un impacto agresivo como un forcejeo) antes de enviar la señal digital al puerto **PMOD JC**.

### Periféricos de Salida
- **Servomotor MG90S:** Actúa como el actuador mecánico del sistema; dado que un candado electromecánico industrial excedía el presupuesto del prototipo, se optó por este componente para validar la lógica de bloqueo planteada. Se controla mediante una señal PWM (*Pulse Width Modulation*) generada por el bloque *AXI Timer* a través de un pin del puerto **PMOD JC**. A diferencia de los demás periféricos, requiere una alimentación mínima de 4.6 V para operar correctamente, por lo que fue alimentado desde el pin `VIN` de una tarjeta ESP32, compartiendo tierra común con los demás componentes para evitar señales erróneas.
- **Buzzer pasivo:** Permite generar respuestas sonoras diferenciadas ante los distintos eventos contemplados en la lógica del proyecto (huella errónea, PIN incorrecto o intento de robo). Funciona mediante la vibración de un cristal excitado a la frecuencia enviada desde el código, operando en un rango de **1 kHz a 5 kHz**. Está conectado a uno de los pines del puerto **PMOD JC** y se controla mediante una salida digital del bloque *AXI GPIO*.

---

##  Arquitectura

Para el desarrollo del biciparqueadero aprovechamos la arquitectura híbrida de la tarjeta **Zybo Z7 (SoC Zynq-7000)**, la cual integra en un mismo chip un procesador **ARM Cortex-A9** (*Processing System* o PS) junto con una matriz lógica programable **FPGA Artix-7** (*Programmable Logic* o PL). Esta estructura nos permitió dividir el funcionamiento del sistema en dos niveles conectados mediante el bus estándar **AMBA AXI4-Lite**:

- **Procesador (PS - Lógica de control y toma de decisiones):** Sobre el núcleo ARM ejecutamos la programación en lenguaje C desarrollada en Vitis. Aquí reside toda la lógica secuencial del sistema: la máquina de estados presentada anteriormente, el registro y validación de huella, el ingreso del PIN y gestión de alertas, la generación aleatoria de la clave de 4 dígitos, el barrido matricial del teclado para leer las teclas pulsadas y la comunicación por consola UART hacia el computador para visualizar mensajes y claves en la terminal.

- **Lógica Programable (PL - Interfaz de periféricos y temporización):** En la sección de la FPGA instanciamos los bloques IP encargados de interactuar directamente con los pines físicos PMOD:
  - **AXI Uartlite:** Gestiona la comunicación serial asíncrona con el lector de huella AS608.
  - **AXI GPIO:** Funciona como interfaz digital paralela para leer el teclado matricial 4x4, recibir los pulsos del sensor piezoeléctrico y enviar la señal de activación al buzzer.
  - **AXI Timer:** Genera la señal periódica PWM necesaria para controlar el ángulo del servomotor que actúa como candado.
  - **Processor System Reset y Reloj (`FCLK_CLK0`):** Sincronizan todos los bloques anteriores bajo una misma referencia de tiempo para garantizar que los baudios del UART y los tiempos del PWM sean exactos.

De esta manera, el procesador ARM actúa como el cerebro que toma las decisiones de seguridad y valida los datos, mientras que los bloques implementados en la FPGA traducen esas órdenes en señales eléctricas precisas hacia los periféricos externos.

---

##  Implementación

### Diagrama de Bloques

<img width="1335" height="687" alt="image" src="https://github.com/user-attachments/assets/cad727b6-9773-4548-9c81-d520ef2b0cb0" />

En este diseño se observa el bloque **AXI Uartlite**, controlador utilizado para la comunicación con el módulo AS608 y configurado a **57600 baudios** (tasa de operación del lector de huella). Asimismo, se encuentra el bloque **AXI GPIO**, donde se configuraron el buzzer, el teclado y el sensor piezoeléctrico: el canal `GPIO` (canal 1) se estableció con 8 bits (uno por cada línea del teclado matricial), mientras que `GPIO2` se configuró con 2 bits (uno como salida para controlar el buzzer y otro como entrada para leer la señal del piezoeléctrico).

Por su parte, el bloque **AXI Timer** se encarga de generar la señal PWM para el movimiento del servomotor, configurado a una frecuencia de **50 Hz** para que el actuador interprete correctamente el ciclo útil. El bloque **Processor System Reset** gestiona el reinicio general del sistema, conectándose a las señales de `reset` de todos los periféricos y recibiendo el pulso de reinicio desde el procesador. La señal de reloj del procesador (`FCLK_CLK0`) se conecta a cada puerto `s_axi_aclk` de los bloques *AXI Uartlite*, *AXI Timer* y *AXI GPIO*, además de conectarse al puerto `M_AXI_GP0_ACLK` del procesador.

> Aunque los protocolos de comunicación de algunos periféricos externos sean asíncronos, internamente se requiere una señal de reloj de referencia común para que los bloques puedan comunicarse adecuadamente con el procesador ARM, muestrear con precisión los baudios del protocolo UART y generar sin desviaciones la señal PWM del servomotor.

### Estructura del Software (Vitis)

Una vez exportado el hardware desde Vivado mediante el archivo `ProyectoFinal.xsa`, el código en lenguaje C ejecutado sobre el procesador ARM se organizó de manera modular en la carpeta `Codigos/`:

- **`AS608.c` / `AS608.h`:** Implementa el protocolo de comunicación serial por paquetes hexadecimales para el lector biométrico, incluyendo las funciones de registro con doble confirmación, almacenamiento en la memoria flash del sensor y búsqueda/verificación de huellas.
- **`Perifericos.c` / `Perifericos.h`:** Controla a bajo nivel los bloques AXI de la FPGA, gestionando el barrido matricial del teclado 4x4, la lectura digital del sensor piezoeléctrico, la generación de tonos variables en el buzzer y el ajuste del ciclo útil PWM en el *AXI Timer* para posicionar el servomotor en `0°` y `90°`.
- **`main.c`:** Ejecuta el bucle principal con la lógica de la Máquina de Estados Finitos (`Slot vacío`, `Guardar`, `Vigilancia / Alertas` y `Sacar`), genera aleatoriamente el PIN de 4 dígitos y envía los mensajes de estado hacia la consola serial.

#### Explicación del código implementado en el proyecto

https://drive.google.com/file/d/1bK-j13xLK_L5ogij9vvFUB4MK4tiDL9X/view?usp=sharing

### Tabla de Conexiones (`.xdc`)

Las siguientes tablas muestran la distribución física de los periféricos según la asignación realizada en el archivo de restricciones `.xdc`. Cabe aclarar que los pines 5, 6, 11 y 12 de los puertos PMOD corresponden exclusivamente a alimentación: los pines **5 y 11** son tierra (`GND`), mientras que los pines **6 y 12** corresponden a voltaje (`VCC`).

#### Asignación de Pines de la FPGA
| Pin PMOD | PMOD JC | PMOD JD | PMOD JE |
| :--- | :---: | :---: | :---: |
| **PIN 1** | `V15` | `T14` | `V12` |
| **PIN 2** | `W15` | `T15` | `W16` |
| **PIN 3** | `T11` | `P14` | `J15` |
| **PIN 4** | `T10` | `R14` | `H15` |
| **PIN 7** | `W14` | `U14` | `V13` |
| **PIN 8** | `Y14` | `U15` | `U17` |
| **PIN 9** | `T12` | `V17` | `T17` |
| **PIN 10** | `U12` | `V18` | `Y17` |

#### Distribución por Periférico
| Pin / Puerto | Buzzer (JC) | AS608 (JE) | Teclado (JD) | Piezo (JC) | Servomotor (JC) |
| :--- | :---: | :---: | :---: | :---: | :---: |
| **PIN 1** | ✓ | ✓ (`TX`) | ✓ (Fila 1) | ✗ | ✗ |
| **PIN 2** | ✗ | ✓ (`RX`) | ✓ (Fila 2) | ✓ | ✗ |
| **PIN 3** | ✗ | ✗ | ✓ (Fila 3) | ✗ | ✓ |
| **PIN 4** | ✗ | ✗ | ✓ (Fila 4) | ✗ | ✗ |
| **PIN 5 (`GND`)** | ✓ | ✓ | ✗ | ✗ | ✗ |
| **PIN 6 (`VCC`)** | ✗ | ✓ | ✗ | ✗ | ✗ |
| **PIN 7** | ✗ | ✗ | ✓ (Columna 1) | ✗ | ✗ |
| **PIN 8** | ✗ | ✗ | ✓ (Columna 2) | ✗ | ✗ |
| **PIN 9** | ✗ | ✗ | ✓ (Columna 3) | ✗ | ✗ |
| **PIN 10** | ✗ | ✗ | ✓ (Columna 4) | ✗ | ✗ |
| **PIN 11 (`GND`)** | ✗ | ✗ | ✗ | ✓ | ✗ |
| **PIN 12 (`VCC`)** | ✗ | ✗ | ✗ | ✗ | ✗ |

**Notas de alimentación y tierras:**
- El servomotor no se alimenta con los 3.3 V proporcionados por la FPGA, ya que requiere una fuente externa de **5 V**; por esta razón, no se conecta al pin `VCC` del puerto PMOD.
- Debido a que implementamos un circuito de protección para el sensor piezoeléctrico, unimos la tierra de dicho circuito con la tierra de la fuente del servomotor y conectamos esa tierra común a la FPGA.
- El buzzer no se conectó a esa tierra común externa porque durante las pruebas presentó fallos de funcionamiento, por lo que se conectó directamente al pin `GND` del puerto PMOD de la FPGA.

---

##  Resultados

Se probaron diferentes escenarios reales que podrían presentarse en el biciparqueadero inteligente, los cuales pueden verificarse en el video de funcionamiento del prototipo. Los resultados obtenidos fueron los siguientes:

- **Inicialización y verificación de periféricos:** Al ejecutar el programa en C sobre la FPGA, el sistema realizó una rutina de comprobación inicial en la que el servomotor efectuó un movimiento de prueba y regresó a su posición inicial de `0°`, acompañado de una señal sonora del buzzer. Con esto confirmamos que los periféricos estaban correctamente conectados y respondiendo.
- **Registro biométrico en tiempo real:** Se validó el enrolamiento de usuarios directamente en el sensor AS608 mediante doble confirmación (colocando el dedo dos veces seguidas), almacenando con éxito las plantillas en la memoria flash interna del módulo.
- **Detección de bicicleta y bloqueo del slot:** Al ubicar la bicicleta sobre el sensor piezoeléctrico, este detectó su presencia y mostró el aviso correspondiente en la terminal. Posteriormente, al colocar una huella registrada, el servomotor giró a `90°` bloqueando la bicicleta en el espacio asignado y generando en la terminal el PIN de seguridad correspondiente para ese usuario.
- **Respuesta ante usuario no autorizado:** Se simuló el caso en el que una persona ajena o malintencionada intenta abrir un espacio que no le corresponde colocando su huella. Como respuesta, el buzzer se activó con un tono específico de advertencia programado en el código y el servomotor se mantuvo firme en `90°`, garantizando el bloqueo de la bicicleta.
- **Detección de forcejeo o intento de robo:** Con la cerradura cerrada (`90°`), se movió la bicicleta de forma brusca para simular un forcejeo. El sensor piezoeléctrico detectó la alteración y disparó una alarma en el buzzer con un tono distinto al de error de huella, manteniendo el servomotor bloqueado en su posición.
- **Doble verificación y apertura (Huella + PIN):** Al acercarse el dueño de la bicicleta y validar su huella correcta, el sistema pasó a solicitar por terminal el PIN generado al momento de guardar. Se comprobó que, si se ingresa un PIN erróneo, el buzzer emite un leve pitido y la máquina de estados regresa a solicitar nuevamente la huella desde el inicio. Cuando ambos datos (huella y PIN) fueron correctos, el servomotor regresó a su posición inicial de `0°`, liberando la bicicleta.
- **Reutilización del espacio por un nuevo usuario:** Una vez retirada la bicicleta y con el espacio nuevamente vacío, se comprobó que otro usuario diferente puede utilizar el biciparqueadero inmediatamente después, repitiendo todo el ciclo de detección, bloqueo y generación de un nuevo PIN de forma segura.

---

##  Limitaciones

1. **Alimentación del servomotor:** El servomotor requiere obligatoriamente **5 V** y una corriente de entre **100 mA y 250 mA** para operar correctamente. Durante las pruebas utilizamos una fuente que entregaba 5 V pero sin la corriente suficiente, lo que impidió su movimiento; por ello, es indispensable garantizar una fuente que suministre tanto la tensión como la corriente adecuadas. En nuestro prototipo empleamos el pin `VIN` de una ESP32 conectada al computador, pero en una implementación real se debe buscar una fuente de alimentación independiente y dedicada.
2. **Interfaz de visualización:** Para observar los mensajes del sistema y el PIN generado utilizamos la consola de Vitis. Sin embargo, para llevar el prototipo a un entorno real se requiere integrar una pantalla física (como un display LCD u OLED) o enviar las credenciales directamente al celular del usuario, lo cual podría implementarse mediante conectividad inalámbrica con una ESP32.
3. **Capacidad de un solo espacio:** El prototipo actual es unitario, es decir, cuenta con un único slot de parqueo. Lo ideal sería escalar el diseño para administrar múltiples cupos simultáneamente y unificar el almacenamiento de huellas en una sola base de datos o memoria centralizada, evitando gestionar cada módulo por separado.
4. **Resistencia mecánica de la cerradura:** Debido a limitaciones de presupuesto, se utilizó un micro servomotor para validar la lógica; no obstante, en un sistema real la cerradura debe ser un **cerrojo electromecánico** capaz de resistir intentos físicos de ruptura.
5. **Sensibilidad del sensor piezoeléctrico:** En ocasiones el sensor no detectaba la bicicleta al primer contacto debido al circuito acondicionador implementado para reducir su susceptibilidad y proteger la entrada de la FPGA, obligando a ejercer algo de presión adicional. Esto podría optimizarse utilizando un sensor de proximidad, el cual detectaría de manera más confiable y sin contacto mecánico la presencia o el alejamiento repentino de la bicicleta.
6. **Vulnerabilidad ante manipulación directa del actuador:** El diseño contempla la detección de forcejeo sobre la bicicleta mediante el piezoeléctrico, pero no detecta si alguien manipula, fuerza o corta directamente la cerradura (servomotor), caso en el cual el buzzer no se activaría.

---

##  Conclusiones

1. No se lograron cumplir la totalidad de los objetivos secundarios planteados inicialmente: el segundo objetivo no se ejecutó mediante programación directa en HDL, ya que todos los bloques necesarios para construir la arquitectura estaban disponibles como IP Cores en Vivado; asimismo, el tercer objetivo se cumplió parcialmente, pues aunque se implementaron los distintos tonos sonoros ante eventos de riesgo y error, no se integraron las notificaciones móviles hacia el usuario.
2. Si bien el sensor piezoeléctrico resulta efectivo para detectar la presencia de la bicicleta y posibles forcejeos sobre su estructura, no permite detectar ataques directos contra la cerradura (servomotor), lo cual representa una vulnerabilidad importante en el diseño actual que debe cubrirse en futuras versiones.
3. El prototipo construido resuelve de manera funcional y sencilla la problemática planteada; sin embargo, para evolucionar hacia un modelo autónomo y aplicable en un entorno real, es necesario incorporar una fuente de alimentación dedicada para el actuador, una interfaz local o móvil para mostrar los mensajes sin depender de un computador y un sistema de alerta remota ante actividad sospechosa.
4. El uso de la arquitectura híbrida de la Zybo Z7 que integra el procesador ARM (PS) con la lógica programable de la FPGA (PL) mediante el bus AXI4-Lite—permitió dividir eficientemente las tareas del sistema: delegamos el control secuencial, la gestión de la máquina de estados y la validación de credenciales al software en C, mientras que el hardware de la FPGA garantizó la temporización precisa de protocolos como UART (57600 baudios) y la generación de señales PWM (50 Hz) sin sobrecargar al procesador.
5. El desarrollo del proyecto consolidó de manera práctica los conceptos trabajados durante el curso de Electrónica Digital 2, evidenciando la importancia del diseño modular tanto en hardware (mediante la interconexión de bloques IP y la asignación de pines en el archivo `.xdc`) como en software, así como la relevancia del acondicionamiento eléctrico y el aislamiento de tierras al integrar periféricos externos de distintas tensiones con una tarjeta de desarrollo.
