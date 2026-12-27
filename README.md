# LRUCache

Implementación de un LRU (Least Recently Used) Cache, basado en las técnicas de programación estudiadas hasta ahora, en adición al paper: *How to teach data structure design: an incremental approach*. 

Instrucciones Implementadas:

* InsertValueKeyPair
* GetValueFromKey
* GetMostRecentKey

Estas 3 instrucciones tienen un tiempo de ejecución de O(1), como veremos a continuación.

## Implementacion

### Estructuras Auxiliares

Una **struct** *Node* que almacena las entradas de llave y data, en adicion a punteros *prev, next* a otros nodos, necesario para la implementación de la siguiente estructura.

Una **clase** *DLList* que representa una lista doblemente enlazada con punteros a su *head, tail*. Esta tiene los metodos de: *insert* (equivalente a un *push_back*), *popFront*, *moveToBack* (mueve un nodo al final sin copiarlo) y *erase* (de forma que se pueda eliminar un elemento a traves de su puntero en tiempo constante)

Una **clase abstracta** *Cache* que tiene los metodos basicos a implementar, pero con funciones virtuales para implementar diferentes criterios de insercion y de *Cache* (en este caso un LRU y un FIFO).

### LRUCache

Consiste en un *HashMap* a punteros a Nodos que se encuentran en una DLList *queue* en donde se mantiene el orden de uso de cada una de las llaves en cuestion.

## Complejidad 

### InsertValueKeyPair O(1)

El metodo consiste en lo siguiente:

* Si la clave ya existe en el *hashMap* (buscar en esta estructura es *O(1)*), se actualiza la data de su nodo y, en el LRU, el mismo nodo se mueve al final del *queue* con *moveToBack* (O(1) a traves de su puntero), sin copiarlo ni crear uno nuevo.
* Caso contrario, solo entonces se crea un nuevo nodo con la clave y data provistas y se inserta al final del *queue*.
* En caso se supere el *maxSize* del queue, se elimina el *head* ya que este corresponde a la clave mas antigua, de modo que el tamaño nunca supera *maxSize*.

La *DLList* es dueña de sus nodos: al destruir un cache se liberan todos.

### GetValueFromKey O(1)

El metodo consiste en lo siguiente:

* Obtiene el puntero al nodo buscando a traves de la llave en el *hashMap* (O(1))
* Su valor se almacena
* Se realiza el proceso anteriormente mencionado para sacar al Nodo a traves de su puntero y llevarlo al final del *queue* en O(1).
* Si la clave no existe, retorna *nullptr*.

El puntero retornado sigue siendo valido hasta que la clave sea expulsada del cache o el cache sea destruido. Actualizar el valor o volver a usar la clave no lo invalida.

### GetMostRecentKey O(1)

El metodo consiste en lo siguiente:

* Retorna el tail del *queue* que corresponde a la ultimo Nodo utilizado O(1), a partir del cual se obtiene su llave.
* Si el cache esta vacio, lanza *std::out_of_range*.

## Uso y restricciones

* *LRUCache* y *FIFOCache* se construyen con su tamaño maximo, por ejemplo `FIFOCache<std::string, int> cache(3);`. En el *FIFOCache* las consultas no cambian el orden de expulsion.
* Un tamaño maximo menor que 1 lanza *std::invalid_argument*.
* Un cache no se puede copiar (el constructor de copia y la asignacion por copia estan eliminados).

## Expiracion (TTL)

* El constructor acepta un TTL por defecto en milisegundos: `LRUCache<K, D> cache(tamano, ttlMs);` (igual para *FIFOCache* y *Cache*). Si se omite vale 0.
* `insertKeyValuePair(k, d)` usa el TTL por defecto; `insertKeyValuePair(k, d, ttlMs)` fija un TTL solo para esa entrada.
* Un TTL de 0 significa que la entrada nunca expira. Un TTL negativo lanza *std::invalid_argument*.
* Una entrada expira cuando `ahora >= ahora_de_insercion + ttl`. Una entrada expirada nunca se retorna: *getValueFromKey* la elimina y retorna *nullptr*, y *getMostRecentKey* nunca retorna una llave expirada (lanza *std::out_of_range* si todas expiraron).
* Actualizar una llave viva reemplaza su valor y su expiracion. Si la llave ya expiro, se elimina y se inserta de nuevo como llave nueva.
* Al insertar una llave nueva en un cache lleno, primero se eliminan las entradas expiradas; solo si sigue lleno se expulsa la mas antigua (head del LRU o del FIFO).
* `removeExpired()` elimina todas las entradas expiradas y retorna cuantas fueron.

Las entradas con TTL se guardan ademas en un indice ordenado por expiracion (`std::multimap`), cuyo iterador vive en el *Node*, asi que nunca se recorren todas las entradas.

## Reloj y estadisticas

* El reloj por defecto es `std::chrono::steady_clock` en milisegundos. `setClock(std::function<long long()>)` lo reemplaza, por ejemplo en las pruebas, que nunca duermen.
* `getStats()` retorna un *CacheStats* con `hits`, `misses`, `evictions` y `expirations`. Solo *getValueFromKey* cuenta aciertos y fallos; una consulta a una entrada expirada cuenta una expiracion y un fallo.
* `resetStats()` pone los cuatro contadores en 0.

### Ejemplo

```cpp
long long ahora = 0;
LRUCache<std::string, int> cache(3, 1000); // TTL por defecto: 1 s
cache.setClock([&ahora]() { return ahora; });
cache.insertKeyValuePair("a", 1);          // expira en 1000
cache.insertKeyValuePair("b", 2, 0);       // nunca expira
ahora = 1000;
cache.getValueFromKey("a");                // nullptr: expiro
CacheStats s = cache.getStats();           // misses == 1, expirations == 1
cache.resetStats();
```

## Programa de demostracion

`main.cpp` lee dos variables de entorno:

* `LRUCACHE_SIZE`: tamaño del cache, por defecto 3, rango 1..1000000.
* `LRUCACHE_TTL_MS`: TTL por defecto en milisegundos, por defecto 0 (sin expiracion), rango 0..86400000.

Un valor que no es un numero o esta fuera de rango detiene el programa con un mensaje que nombra la variable. Con los valores por defecto la salida no cambia.

## Costos con TTL

* Una consulta a una entrada sin TTL sigue siendo O(1), con una sola comparacion extra (`expiresAt != 0`); no se llama al reloj.
* Insertar o actualizar con TTL, y expirar una entrada, cuesta O(log n) por el indice.
* Eliminar k entradas expiradas cuesta O(k log n).

## Pruebas

Las pruebas estan en `src/tests.cpp` y no usan ningun framework. Se compilan con AddressSanitizer y UndefinedBehaviorSanitizer y se ejecutan con:

```
make -C src test
```

El comando termina con error si falla un *CHECK*, si hay una fuga de memoria, un comportamiento indefinido o un crash.