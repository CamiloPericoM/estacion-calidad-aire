-- Base de datos de la estacion de calidad del aire
--
-- Dos tablas relacionadas: cada evento apunta a la lectura que lo
-- provoco, asi se puede responder "que media el sensor justo cuando
-- arranco el extractor" sin cruzar fechas a mano.
--
-- CREATE TABLE IF NOT EXISTS no toca una tabla que ya exista. Si la base
-- viene de una version anterior y le falta distancia_cm, el notebook
-- la agrega solo al conectarse.

CREATE DATABASE IF NOT EXISTS estacion
  CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci;

USE estacion;

CREATE TABLE IF NOT EXISTS lecturas (
  id           INT AUTO_INCREMENT PRIMARY KEY,
  tomada_en    DATETIME     NOT NULL,
  mq135_mv     DECIMAL(7,1) NULL,          -- NULL si la lectura no era creible
  indice       DECIMAL(6,2) NULL,          -- % sobre la linea base del gas
  polvo_ugm3   DECIMAL(6,1) NULL,
  temperatura  DECIMAL(4,1) NULL,          -- NULL si el DHT22 no respondio
  humedad      DECIMAL(4,1) NULL,
  distancia_cm DECIMAL(5,1) NULL,          -- Sharp; 80 = "80 cm o mas"
  presencia    TINYINT(1)   NOT NULL DEFAULT 0,
  nivel        ENUM('verde','amarillo','rojo') NOT NULL,
  ventilador   TINYINT(1)   NOT NULL DEFAULT 0,
  buzzer       TINYINT(1)   NOT NULL DEFAULT 0,

  INDEX idx_fecha (tomada_en),
  INDEX idx_nivel (nivel)
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS eventos (
  id          INT AUTO_INCREMENT PRIMARY KEY,
  ocurrido_en DATETIME NOT NULL,
  tipo        ENUM('arranque','calibracion','cambio_nivel',
                   'ventilador_on','ventilador_off',
                   'buzzer_on','buzzer_off','peligro',
                   'sensor_invalido','esp32_sin_respuesta',
                   'esp32_recuperada') NOT NULL,
  detalle     VARCHAR(255) NULL,
  lectura_id  INT NULL,

  INDEX idx_tipo (tipo),
  INDEX idx_fecha_evento (ocurrido_en),

  CONSTRAINT fk_evento_lectura
    FOREIGN KEY (lectura_id) REFERENCES lecturas(id)
    ON DELETE SET NULL
) ENGINE=InnoDB;

-- Cambie la clave de ejemplo aqui y en ESTACION_DB_PASSWORD (ver
-- docs/Instalacion.md).
--
-- Usuario propio del proyecto. Conectarse como root por TCP no suele
-- funcionar en Ubuntu: root usa autenticacion por socket y rechaza la
-- contrasena. Con este usuario, Python entra sin rodeos.
CREATE USER IF NOT EXISTS 'estacion'@'localhost' IDENTIFIED BY 'cambiar_esta_clave';

-- El ALTER no sobra: si el usuario ya existia de otro proyecto, el
-- CREATE de arriba no hace nada y la clave sigue siendo la vieja. Con
-- esta linea el archivo deja la base en el mismo estado se ejecute una
-- vez o diez.
ALTER USER 'estacion'@'localhost' IDENTIFIED BY 'cambiar_esta_clave';

GRANT ALL PRIVILEGES ON estacion.* TO 'estacion'@'localhost';
FLUSH PRIVILEGES;
