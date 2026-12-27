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

## ConcurrentCache

*LRUCache* y *FIFOCache* no son seguros entre hilos: en el LRU incluso una consulta reordena la lista, y *getValueFromKey* devuelve un puntero al interior del cache que otro hilo puede invalidar. Siguen siendo de un solo hilo y sin lock.

`src/ConcurrentCache.hpp` envuelve cualquiera de los dos y se puede usar desde varios hilos a la vez:

```cpp
ConcurrentCache<std::string, int> lru(100);            // LRUCache por defecto
ConcurrentCache<std::string, int, FIFOCache> fifo(100);
lru.insert("a", 1);
int v;
if (lru.get("a", v)) { /* v es una copia */ }
std::string k = lru.mostRecentKey();                    // std::out_of_range si esta vacio
int n = lru.size();
int x = lru.getOrCompute("b", [] { return calculoCaro(); });
```

### Cuando usarlo

* Un cache compartido entre varios hilos.
* Valores caros que deben calcularse una sola vez con *getOrCompute*: si varios hilos piden la misma clave a la vez, la funcion se ejecuta una sola vez y todos reciben el mismo valor. El calculo se hace sin el lock, asi que no bloquea a otras claves.

Con un solo hilo no conviene: *LRUCache* o *FIFOCache* bastan y no pagan ninguno de estos costos.

### Costos

* Un unico *std::mutex* global que serializa todas las operaciones, consultas incluidas, porque en el LRU una consulta tambien reordena la lista (un lock de lectores/escritores no ayudaria).
* Una copia del valor en cada lectura (*get* y *getOrCompute*): nunca se entrega un puntero ni una referencia al interior del cache.
* Una tabla de calculos en curso y, por cada calculo, un *std::promise* con su *std::shared_future*.

### Excepciones

Si la funcion de *getOrCompute* lanza una excepcion, la reciben quien la llamo y todos los hilos que esperaban esa clave; no se guarda nada y la siguiente llamada vuelve a calcular. Mientras una clave se calcula, *get* no espera: responde con lo que el cache tiene en ese momento.

## Pruebas

Las pruebas estan en `src/tests.cpp` y no usan ningun framework. Se compilan con AddressSanitizer y UndefinedBehaviorSanitizer y se ejecutan con:

```
make -C src test
```

El comando termina con error si falla un *CHECK*, si hay una fuga de memoria, un comportamiento indefinido o un crash.

`make -C src test` ejecuta dos binarios: `tests` (todas las pruebas, con ASan/UBSan) y `tests_tsan` (solo las pruebas de *ConcurrentCache*, compiladas con `-fsanitize=thread`). Las pruebas concurrentes solas con ThreadSanitizer se ejecutan con:

```
make -C src tsan
```

En kernels con mucha aleatorizacion de memoria, ThreadSanitizer se ejecuta con `setarch -R` (sin ASLR) cuando esta disponible.