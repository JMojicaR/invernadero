# invernadero
Control y monitoreo de plantas domesticas

## Descripción del Proyecto
Este proyecto se centra en el control y monitoreo de plantas domésticas utilizando un sistema basado en Arduino. El sistema incluye sensores de temperatura y humedad, así como un LED RGB para indicar el estado de las plantas.

## Estructura del Proyecto
- **firmware_scripts/**: Contiene los scripts de firmware para el monitor de estación.
  - **monitor-station/**: Código fuente para el monitor de estación.
    - `monitor-station.ino`: Código principal que gestiona la lectura de sensores y la comunicación con la red.
- **test_requests.http**: Archivo que contiene ejemplos de solicitudes HTTP para interactuar con el sistema.

## Detalles del Código
### monitor-station.ino
- **Librerías Utilizadas**:
  - `Adafruit_NeoPixel`: Para controlar el LED RGB.
  - `WiFi`: Para la conexión a la red Wi-Fi.
  - `WebServer`: Para manejar las solicitudes HTTP.
  - `ArduinoJson`: Para el manejo de datos en formato JSON.
  - `DHT`: Para la lectura de datos del sensor de temperatura y humedad.

- **Definiciones**:
  - `DHT_PIN`: Pin de comunicación para el sensor DHT.
  - `DHTTYPE`: Tipo de sensor DHT utilizado (DHT11).
  - `RGB_LED`: Pin del LED RGB.
  - `NUMPIXELS`: Número de LEDs en la tira.

### test_requests.http
- **Ejemplos de Solicitudes**:
  - **Encender LED Rojo**:
    ```http
    POST http://192.168.100.59:80/api/config
    Content-Type: application/json
    {
      "color": "Red",
      "threshold": 3
    }
    ```
  - **Encender LED Verde**:
    ```http
    POST http://192.168.100.59:80/api/config
    Content-Type: application/json
    {
      "color": "Green",
      "threshold": 3
    }
    ```
  - **Encender LED Azul**:
    ```http
    POST http://192.168.100.59:80/api/config
    Content-Type: application/json
    {
      "color": "Blue",
      "threshold": 3
    }
    ```

## Instalación
1. Clonar el repositorio.
2. Abrir el archivo `monitor-station.ino` en el IDE de Arduino.
3. Configurar las credenciales de Wi-Fi.
4. Subir el código al microcontrolador.

## Uso
- Realizar solicitudes HTTP para controlar el LED y monitorear el estado de las plantas.

## Contribuciones
Las contribuciones son bienvenidas. Por favor, abre un issue o un pull request para discutir cambios.
