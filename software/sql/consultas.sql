-- Las tres consultas del trabajo, tal como las ejecuta el notebook.
-- Los signos %s son marcadores de parametro: el valor viaja aparte de
-- la sentencia, nunca pegado dentro del texto.

-- 1. Como evoluciono el aire: promedio y maximo del indice por hora.
SELECT DATE_FORMAT(tomada_en, '%Y-%m-%d %H:00') AS hora,
       COUNT(*)            AS lecturas,
       ROUND(AVG(indice),2)      AS gas_promedio,
       ROUND(MAX(indice),2)      AS gas_maximo,
       ROUND(AVG(polvo_ugm3),1)  AS polvo_promedio,
       ROUND(MAX(polvo_ugm3),1)  AS polvo_maximo,
       ROUND(MAX(temperatura),1) AS temp_maxima
FROM lecturas
WHERE tomada_en BETWEEN %s AND %s
GROUP BY hora
ORDER BY hora;

-- 2. Cuanto trabajo cada actuador: conteo de activaciones por tipo.
SELECT tipo,
       COUNT(*) AS veces,
       MIN(ocurrido_en) AS primera,
       MAX(ocurrido_en) AS ultima
FROM eventos
WHERE ocurrido_en BETWEEN %s AND %s
GROUP BY tipo
ORDER BY veces DESC;

-- 3. Que estaba midiendo el sensor cuando se disparo cada evento.
--    Aqui se ve la relacion entre las dos tablas.
SELECT e.ocurrido_en,
       e.tipo,
       e.detalle,
       l.mq135_mv,
       l.indice,
       l.polvo_ugm3,
       l.temperatura,
       l.distancia_cm,
       l.nivel,
       l.presencia
FROM eventos e
JOIN lecturas l ON l.id = e.lectura_id
WHERE e.tipo = %s
ORDER BY e.ocurrido_en DESC
LIMIT %s;
