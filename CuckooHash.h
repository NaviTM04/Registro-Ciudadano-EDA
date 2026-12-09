
#ifndef CUCKOO_HASH_H
#define CUCKOO_HASH_H

// Bibliotecas necesarias.
#include <vector>
#include <string>
#include <cstdint>
#include <cstddef>

// Clase encargada de administrar el índice
// mediante el algoritmo Cuckoo Hashing.
class CuckooHash {

private:

    // Valor especial que representa una posición vacía.
    static constexpr uint32_t VACIO = UINT32_MAX;

    // Estructura compacta que representa una entrada del índice.
    struct EntradaIndice {
        uint32_t dni;
        uint64_t posicion;
    };

    // Almacena los DNI y sus posiciones en el archivo binario.
    std::vector<EntradaIndice> entradas;

    // Indica si cada entrada está activa.
    std::vector<bool> activo;

    // Índices de las posiciones disponibles para reutilización.
    std::vector<uint32_t> posicionesLibres;

    // Primera y segunda tabla hash.
    std::vector<uint32_t> tabla1;
    std::vector<uint32_t> tabla2;

    // Semillas de las funciones hash.
    uint64_t semilla1;
    uint64_t semilla2;

    // Cantidad de entradas activas.
    size_t cantidadActivos;

    // Máximo de desplazamientos permitidos.
    static constexpr size_t MAX_DESPLAZAMIENTOS = 500;

    // Calcula la posición en la primera tabla.
    size_t hash1(uint32_t dni) const;

    // Calcula la posición en la segunda tabla.
    size_t hash2(uint32_t dni) const;

    // Mezcla un valor numérico.
    uint64_t mezclar(uint64_t valor) const;

    // Intenta ubicar una entrada en las tablas.
    bool ubicar(uint32_t indice);

    // Reconstruye las tablas cuando una inserción falla.
    void reconstruir();

public:

    // Constructor.
    explicit CuckooHash(size_t cantidadEsperada = 100000);

    // Inserta un DNI y su posición en el archivo.
    bool insertar(uint32_t dni, uint64_t posicion);

    // Busca un DNI y devuelve su posición.
    bool buscar(uint32_t dni, uint64_t& posicion) const;


    // Obtiene una cantidad determinada de DNI aleatorios
    // pertenecientes a ciudadanos activos, evitando duplicados.
    bool obtenerDniAleatorios(
        size_t cantidad,
        std::vector<uint32_t>& resultado
    ) const;


    // Elimina una entrada mediante su DNI.
    bool eliminar(uint32_t dni);

    // Devuelve la cantidad de entradas activas.
    size_t cantidad() const;

    // Devuelve la capacidad de cada tabla hash.
    size_t capacidadPorTabla() const;

    // Guarda el estado completo del índice en un archivo binario.
    bool guardarIndice(const std::string& ruta) const;

    // Recupera el índice desde un archivo binario.
    bool cargarIndice(const std::string& ruta);
};

#endif
