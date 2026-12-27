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

## Pruebas

Las pruebas estan en `src/tests.cpp` y no usan ningun framework. Se compilan con AddressSanitizer y UndefinedBehaviorSanitizer y se ejecutan con:

```
make -C src test
```

El comando termina con error si falla un *CHECK*, si hay una fuga de memoria, un comportamiento indefinido o un crash.