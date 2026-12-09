
#include "CuckooHash.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>
#include <fstream>
#include <new>
#include <random>
#include <unordered_set>

#include <filesystem>
#include <system_error>

#ifdef _WIN32
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif

    #include <windows.h>
#endif



// ==========================================
// PERSISTENCIA DEL INDICE CUCKOO HASHING
// GUARDAR Y RECUPERAR EL INDICE EN ARCHIVO BINARIO
// ==========================================
namespace {

    template <typename T>
    bool escribirBinario(std::ofstream& archivo, const T& valor) {
        archivo.write(
            reinterpret_cast<const char*>(&valor),
            sizeof(T)
        );

        return archivo.good();
    }

    template <typename T>
    bool leerBinario(std::ifstream& archivo, T& valor) {
        archivo.read(
            reinterpret_cast<char*>(&valor),
            sizeof(T)
        );

        return archivo.good();
    }

}



// ==========================================
// CONSTRUCTOR
// ==========================================

CuckooHash::CuckooHash(size_t cantidadEsperada)
    : semilla1(0x123456789ABCDEF0ULL),
      semilla2(0xFEDCBA9876543210ULL),
      cantidadActivos(0) {

    // Calculamos la capacidad inicial de cada tabla.
    size_t capacidad = static_cast<size_t>(
        std::ceil(cantidadEsperada / 0.90)
    );

    capacidad = std::max<size_t>(capacidad, 2);

    // Reservamos memoria para las entradas esperadas.
    entradas.reserve(cantidadEsperada);
    activo.reserve(cantidadEsperada);

    // Inicializamos ambas tablas con posiciones vacias.
    tabla1.assign(capacidad, VACIO);
    tabla2.assign(capacidad, VACIO);
}

// ==========================================
// MEZCLA DE VALORES
// ==========================================

uint64_t CuckooHash::mezclar(uint64_t valor) const {

    valor += 0x9E3779B97F4A7C15ULL;

    valor = (valor ^ (valor >> 30))
        * 0xBF58476D1CE4E5B9ULL;

    valor = (valor ^ (valor >> 27))
        * 0x94D049BB133111EBULL;

    return valor ^ (valor >> 31);
}

// ==========================================
// PRIMERA FUNCION HASH
// ==========================================

size_t CuckooHash::hash1(uint32_t dni) const {

    uint64_t hash = mezclar(
        static_cast<uint64_t>(dni) ^ semilla1
    );

    return hash % tabla1.size();
}

// ==========================================
// SEGUNDA FUNCION HASH
// ==========================================

size_t CuckooHash::hash2(uint32_t dni) const {

    uint64_t hash = mezclar(
        static_cast<uint64_t>(dni) ^ semilla2
    );

    return hash % tabla2.size();
}

// ==========================================
// UBICAR UNA ENTRADA EN LAS TABLAS
// ==========================================

bool CuckooHash::ubicar(uint32_t indice) {

    struct Movimiento {
        bool primeraTabla;
        size_t posicion;
    };

    // Arreglo temporal en pila para registrar intercambios.
    // Evitamos reservar memoria dinamica en cada insercion.
    std::array<Movimiento, MAX_DESPLAZAMIENTOS> movimientos;

    size_t cantidadMovimientos = 0;

    uint32_t actual = indice;

    bool usarPrimeraTabla = true;

    for (size_t intento = 0;
         intento < MAX_DESPLAZAMIENTOS;
         intento++) {

        size_t posicionHash = usarPrimeraTabla
            ? hash1(entradas[actual].dni)
            : hash2(entradas[actual].dni);

        uint32_t& posicion = usarPrimeraTabla
            ? tabla1[posicionHash]
            : tabla2[posicionHash];

        // Si encontramos una posicion vacia,
        // colocamos la entrada y terminamos.
        if (posicion == VACIO) {

            posicion = actual;

            return true;
        }

        // Registramos el intercambio para poder revertirlo.
        movimientos[cantidadMovimientos++] = {
            usarPrimeraTabla,
            posicionHash
        };

        // Desplazamos la entrada que ocupaba la posicion.
        std::swap(posicion, actual);

        // Alternamos entre ambas tablas.
        usarPrimeraTabla = !usarPrimeraTabla;
    }

    // ======================================
    // REVERSIÓN DE LOS DESPLAZAMIENTOS
    // ======================================

    // Si no encontramos espacio, revertimos los intercambios
    // en orden inverso para restaurar las tablas.
    for (size_t i = cantidadMovimientos; i > 0; i--) {

        const Movimiento& movimiento = movimientos[i - 1];

        uint32_t& posicion = movimiento.primeraTabla
            ? tabla1[movimiento.posicion]
            : tabla2[movimiento.posicion];

        std::swap(posicion, actual);
    }

    return false;
}

// ==========================================
// RECONSTRUIR LAS TABLAS
// ==========================================

void CuckooHash::reconstruir() {

    // Conservamos las tablas y semillas anteriores.
    // Solo las reemplazaremos si la reconstruccion tiene exito.
    std::vector<uint32_t> tabla1Anterior = std::move(tabla1);
    std::vector<uint32_t> tabla2Anterior = std::move(tabla2);

    uint64_t semilla1Anterior = semilla1;
    uint64_t semilla2Anterior = semilla2;

    size_t capacidad = tabla1Anterior.size();

    try {

        // Realizamos hasta 8 intentos.
        for (int intento = 0; intento < 8; intento++) {

            // Despues de cuatro intentos, aumentamos la capacidad.
            if (intento == 4) {

                if (capacidad >
                    std::numeric_limits<size_t>::max() / 2) {

                    throw std::length_error(
                        "Capacidad de Cuckoo Hash excedida."
                    );
                }

                capacidad *= 2;
            }

            // Cambiamos las semillas para obtener
            // nuevas distribuciones hash.
            semilla1 += 0x9E3779B97F4A7C15ULL;

            semilla2 += 0xBF58476D1CE4E5B9ULL;

            // Creamos dos tablas limpias.
            tabla1.assign(capacidad, VACIO);
            tabla2.assign(capacidad, VACIO);

            bool correcto = true;

            // Reinsertamos todas las entradas activas.
            for (size_t i = 0; i < entradas.size(); i++) {

                if (!activo[i]) {
                    continue;
                }

                if (!ubicar(static_cast<uint32_t>(i))) {

                    correcto = false;

                    break;
                }
            }

            // Si todas las entradas fueron ubicadas,
            // conservamos las nuevas tablas.
            if (correcto) {
                return;
            }
        }

        throw std::runtime_error(
            "No se pudo reconstruir la tabla Cuckoo Hash."
        );

    } catch (...) {

        // Restauramos las tablas originales.
        tabla1 = std::move(tabla1Anterior);
        tabla2 = std::move(tabla2Anterior);

        // Restauramos las semillas originales.
        semilla1 = semilla1Anterior;
        semilla2 = semilla2Anterior;

        throw;
    }
}

// ==========================================
// INSERTAR DNI Y POSICION
// ==========================================


bool CuckooHash::insertar(
    uint32_t dni,
    uint64_t posicion
) {

    // Comprobamos si el DNI ya existe.
    uint64_t posicionExistente;

    if (buscar(dni, posicionExistente)) {
        return false;
    }

    uint32_t indice;
    bool reutilizando = !posicionesLibres.empty();

    EntradaIndice entradaAnterior{};

    // ======================================
    // PREPARAR LA NUEVA ENTRADA
    // ======================================

    if (reutilizando) {

        // Tomamos la última posición libre,
        // pero todavía no la retiramos de la lista.
        indice = posicionesLibres.back();

        // Conservamos los datos anteriores por seguridad.
        entradaAnterior = entradas[indice];

        // Actualizamos la entrada reutilizada.
        entradas[indice] = { dni, posicion };

        activo[indice] = true;

    } else {

        // Verificamos el límite de índices disponibles.
        if (entradas.size() >= VACIO) {

            throw std::length_error(
                "Se alcanzo el limite de indices."
            );
        }

        indice = static_cast<uint32_t>(entradas.size());

        // Reservamos memoria antes de modificar los vectores.
        // Así evitamos que uno crezca y el otro falle.
        entradas.reserve(entradas.size() + 1);
        activo.reserve(activo.size() + 1);

        // Agregamos la nueva entrada.
        entradas.push_back({ dni, posicion });
        activo.push_back(true);
    }

    try {

        // ======================================
        // INSERTAR EN LAS TABLAS CUCKOO
        // ======================================

        // Intentamos ubicar la entrada mediante desplazamientos.
        if (!ubicar(indice)) {

            // Si no encontramos espacio, reconstruimos las tablas.
            reconstruir();
        }

    } catch (...) {

        // ======================================
        // RESTAURAR EL ESTADO ANTERIOR
        // ======================================

        if (reutilizando) {

            // Restauramos los datos de la entrada reutilizada.
            entradas[indice] = entradaAnterior;

            activo[indice] = false;

            // La posición libre sigue en la lista,
            // porque todavía no la habíamos retirado.

        } else {

            // Eliminamos la entrada nueva de ambos vectores.
            // pop_back no necesita reservar memoria.
            activo.pop_back();
            entradas.pop_back();
        }

        throw;
    }

    // ======================================
    // CONFIRMAR LA INSERCION
    // ======================================

    // Si reutilizamos una posición, ahora sí la retiramos
    // de la lista de posiciones libres.
    if (reutilizando) {
        posicionesLibres.pop_back();
    }

    // Actualizamos la cantidad de entradas activas.
    cantidadActivos++;

    return true;
}


// ==========================================
// BUSCAR DNI
// ==========================================

bool CuckooHash::buscar(
    uint32_t dni,
    uint64_t& posicion
) const {

    // Buscamos primero en la tabla 1.
    uint32_t indice = tabla1[hash1(dni)];

    if (indice != VACIO &&
        activo[indice] &&
        entradas[indice].dni == dni) {

        posicion = entradas[indice].posicion;

        return true;
    }

    // Si no aparece, buscamos en la tabla 2.
    indice = tabla2[hash2(dni)];

    if (indice != VACIO &&
        activo[indice] &&
        entradas[indice].dni == dni) {

        posicion = entradas[indice].posicion;

        return true;
    }

    return false;
}



// ==========================================
// OBTENER DNI ALEATORIOS DE CIUDADANOS ACTIVOS
// ==========================================

bool CuckooHash::obtenerDniAleatorios(
    size_t cantidad,
    std::vector<uint32_t>& resultado
) const {

    resultado.clear();

    // No se puede solicitar una cantidad mayor
    // que el número de ciudadanos activos.
    if (cantidad > cantidadActivos) {
        return false;
    }

    // Si se solicita cero DNI, la operación termina.
    if (cantidad == 0) {
        return true;
    }

    // Estructura auxiliar para evitar DNI repetidos.
    std::unordered_set<uint32_t> seleccionados;

    resultado.reserve(cantidad);
    seleccionados.reserve(cantidad);

    // Generador de números aleatorios.
    std::random_device dispositivo;
    std::mt19937_64 generador(dispositivo());

    // Distribución para seleccionar posiciones
    // dentro del vector de entradas.
    std::uniform_int_distribution<size_t> distribucion(
        0,
        entradas.size() - 1
    );

    // Intentamos obtener la muestra mediante
    // selecciones aleatorias de posiciones.
    size_t intentos = 0;

    size_t limiteIntentos =
        cantidad > (std::numeric_limits<size_t>::max() - 1000) / 20
        ? std::numeric_limits<size_t>::max()
        : cantidad * 20 + 1000;

    while (resultado.size() < cantidad &&
           intentos < limiteIntentos) {

        size_t indice = distribucion(generador);

        intentos++;

        // Ignoramos las entradas eliminadas.
        if (!activo[indice]) {
            continue;
        }

        uint32_t dni = entradas[indice].dni;

        // Solo agregamos DNI que no hayan sido seleccionados.
        if (seleccionados.insert(dni).second) {
            resultado.push_back(dni);
        }
    }

    // Si la selección aleatoria no completó la muestra,
    // recorremos las entradas restantes como respaldo.
    if (resultado.size() < cantidad) {

        for (size_t i = 0;
             i < entradas.size() && resultado.size() < cantidad;
             i++) {

            if (!activo[i]) {
                continue;
            }

            uint32_t dni = entradas[i].dni;

            if (seleccionados.insert(dni).second) {
                resultado.push_back(dni);
            }
        }
    }

    // Confirmamos que se haya obtenido la cantidad solicitada.
    return resultado.size() == cantidad;
}


// ==========================================
// ELIMINAR DNI
// ==========================================


bool CuckooHash::eliminar(uint32_t dni) {

    size_t posicion1 = hash1(dni);
    size_t posicion2 = hash2(dni);

    uint32_t indice = tabla1[posicion1];

    // ======================================
    // BUSCAR EN LA PRIMERA TABLA
    // ======================================

    if (indice != VACIO &&
        activo[indice] &&
        entradas[indice].dni == dni) {

        // Primero registramos la posición libre.
        // Si falla la asignación de memoria,
        // la tabla todavía permanece intacta.
        posicionesLibres.push_back(indice);

        // Ahora sí eliminamos la entrada.
        tabla1[posicion1] = VACIO;

        activo[indice] = false;

        cantidadActivos--;

        return true;
    }

    // ======================================
    // BUSCAR EN LA SEGUNDA TABLA
    // ======================================

    indice = tabla2[posicion2];

    if (indice != VACIO &&
        activo[indice] &&
        entradas[indice].dni == dni) {

        // Registramos primero la posición libre.
        posicionesLibres.push_back(indice);

        // Eliminamos la entrada de la tabla.
        tabla2[posicion2] = VACIO;

        activo[indice] = false;

        cantidadActivos--;

        return true;
    }

    return false;
}


// ==========================================
// CANTIDAD DE ENTRADAS ACTIVAS
// ==========================================

size_t CuckooHash::cantidad() const {

    return cantidadActivos;
}

// ==========================================
// CAPACIDAD POR TABLA
// ==========================================

size_t CuckooHash::capacidadPorTabla() const {

    return tabla1.size();
}



// ==========================================
// GUARDAR INDICE EN ARCHIVO BINARIO
// ==========================================



bool CuckooHash::guardarIndice(const std::string& ruta) const {

    // Ruta del archivo original.
    std::filesystem::path rutaOriginal(ruta);

    // Archivo temporal para guardar el nuevo índice.
    std::filesystem::path rutaTemporal = rutaOriginal;
    rutaTemporal += ".tmp";

    // Abrimos el archivo temporal.
    std::ofstream archivo(
        rutaTemporal,
        std::ios::binary | std::ios::trunc
    );

    if (!archivo.is_open()) {
        return false;
    }

    // Función para cancelar el guardado y eliminar
    // el archivo temporal si ocurre algún error.
    auto cancelarGuardado = [&]() {
        archivo.close();

        std::error_code error;
        std::filesystem::remove(rutaTemporal, error);

        return false;
    };

    // Identificador del formato del índice.
    const char magia[8] = {
        'C', 'K', 'O', 'O', 'I', 'D', 'X', '1'
    };

    // Versión del formato.
    const uint32_t version = 1;

    // Cantidades del índice.
    const uint64_t totalEntradas = entradas.size();
    const uint64_t totalActivos = cantidadActivos;
    const uint64_t capacidad1 = tabla1.size();
    const uint64_t capacidad2 = tabla2.size();
    const uint64_t totalLibres = posicionesLibres.size();

    // Escribimos la cabecera.
    archivo.write(magia, sizeof(magia));

    if (!archivo.good() ||
        !escribirBinario(archivo, version) ||
        !escribirBinario(archivo, semilla1) ||
        !escribirBinario(archivo, semilla2) ||
        !escribirBinario(archivo, totalEntradas) ||
        !escribirBinario(archivo, totalActivos) ||
        !escribirBinario(archivo, capacidad1) ||
        !escribirBinario(archivo, capacidad2) ||
        !escribirBinario(archivo, totalLibres)) {

        return cancelarGuardado();
    }

    // Guardamos las entradas.
    for (const EntradaIndice& entrada : entradas) {

        if (!escribirBinario(archivo, entrada.dni) ||
            !escribirBinario(archivo, entrada.posicion)) {

            return cancelarGuardado();
        }
    }

    // Guardamos los estados.
    for (size_t i = 0; i < activo.size(); i++) {

        const uint8_t estado = activo[i] ? 1 : 0;

        if (!escribirBinario(archivo, estado)) {
            return cancelarGuardado();
        }
    }

    // Guardamos las posiciones libres.
    for (uint32_t indice : posicionesLibres) {

        if (!escribirBinario(archivo, indice)) {
            return cancelarGuardado();
        }
    }

    // Guardamos la primera tabla.
    for (uint32_t indice : tabla1) {

        if (!escribirBinario(archivo, indice)) {
            return cancelarGuardado();
        }
    }

    // Guardamos la segunda tabla.
    for (uint32_t indice : tabla2) {

        if (!escribirBinario(archivo, indice)) {
            return cancelarGuardado();
        }
    }

    // Forzamos la escritura de los datos pendientes.
    archivo.flush();

    if (!archivo.good()) {
        return cancelarGuardado();
    }

    // Cerramos el archivo temporal.
    archivo.close();

    if (archivo.fail()) {

        std::error_code error;
        std::filesystem::remove(rutaTemporal, error);

        return false;
    }

    // Reemplazamos el índice original únicamente
    // cuando el archivo temporal se escribió correctamente.

#ifdef _WIN32

    if (!MoveFileExW(
        rutaTemporal.c_str(),
        rutaOriginal.c_str(),
        MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH
    )) {

        std::error_code error;
        std::filesystem::remove(rutaTemporal, error);

        return false;
    }

#else

    std::error_code error;

    std::filesystem::rename(
        rutaTemporal,
        rutaOriginal,
        error
    );

    if (error) {

        std::filesystem::remove(rutaTemporal, error);

        return false;
    }

#endif

    return true;
}



// ==========================================
// CARGAR INDICE DESDE ARCHIVO BINARIO
// ==========================================

bool CuckooHash::cargarIndice(const std::string& ruta) {

    // Abrimos el archivo en modo binario para lectura.
    std::ifstream archivo(ruta, std::ios::binary);

    if (!archivo.is_open()) {
        return false;
    }

    // Leemos y comprobamos la identificación del archivo.
    char magia[8];

    const char magiaEsperada[8] = {
        'C', 'K', 'O', 'O', 'I', 'D', 'X', '1'
    };

    archivo.read(magia, sizeof(magia));

    if (!archivo.good() ||
        !std::equal(
            magia,
            magia + sizeof(magia),
            magiaEsperada
        )) {

        return false;
    }

    // Variables temporales para recuperar la cabecera.
    uint32_t version;
    uint64_t nuevaSemilla1;
    uint64_t nuevaSemilla2;

    uint64_t totalEntradas;
    uint64_t totalActivos;
    uint64_t capacidad1;
    uint64_t capacidad2;
    uint64_t totalLibres;

    // Leemos todos los campos de la cabecera.
    if (!leerBinario(archivo, version) ||
        !leerBinario(archivo, nuevaSemilla1) ||
        !leerBinario(archivo, nuevaSemilla2) ||
        !leerBinario(archivo, totalEntradas) ||
        !leerBinario(archivo, totalActivos) ||
        !leerBinario(archivo, capacidad1) ||
        !leerBinario(archivo, capacidad2) ||
        !leerBinario(archivo, totalLibres)) {

        return false;
    }

    // Comprobamos la versión del formato.
    if (version != 1) {
        return false;
    }

    // Verificamos que las cantidades sean coherentes.
    if (totalActivos > totalEntradas ||
        totalLibres != totalEntradas - totalActivos ||
        totalEntradas >= VACIO ||
        capacidad1 == 0 ||
        capacidad2 == 0) {

        return false;
    }

    // Comprobamos que las cantidades puedan representarse
    // correctamente mediante size_t en esta computadora.
    if (totalEntradas > std::numeric_limits<size_t>::max() ||
        capacidad1 > std::numeric_limits<size_t>::max() ||
        capacidad2 > std::numeric_limits<size_t>::max() ||
        totalLibres > std::numeric_limits<size_t>::max()) {

        return false;
    }


    // ======================================
    // VALIDAR EL TAMAÑO REAL DEL ARCHIVO
    // ======================================

    // Calculamos el tamaño esperado de los datos.
    // Cada entrada ocupa 12 bytes:
    // 4 bytes para el DNI y 8 bytes para su posición.
    const uint64_t MAXIMO = std::numeric_limits<uint64_t>::max();

    // Comprobamos que las multiplicaciones no produzcan desbordamiento.
    if (totalEntradas > MAXIMO / 12 ||
        totalLibres > MAXIMO / 4 ||
        capacidad1 > MAXIMO / 4 ||
        capacidad2 > MAXIMO / 4) {

        return false;
    }

    uint64_t bytesEsperados = totalEntradas * 12;

    // Agregamos los estados de las entradas.
    if (bytesEsperados > MAXIMO - totalEntradas) {
        return false;
    }

    bytesEsperados += totalEntradas;

    // Agregamos las posiciones libres.
    uint64_t bytesLibres = totalLibres * 4;

    if (bytesEsperados > MAXIMO - bytesLibres) {
        return false;
    }

    bytesEsperados += bytesLibres;

    // Agregamos el contenido de ambas tablas.
    uint64_t bytesTabla1 = capacidad1 * 4;
    uint64_t bytesTabla2 = capacidad2 * 4;

    if (bytesEsperados > MAXIMO - bytesTabla1) {
        return false;
    }

    bytesEsperados += bytesTabla1;

    if (bytesEsperados > MAXIMO - bytesTabla2) {
        return false;
    }

    bytesEsperados += bytesTabla2;



       // La cabecera ocupa 68 bytes.
    const uint64_t TAM_CABECERA_INDICE = 68;

    // Comprobamos que sumar la cabecera no produzca desbordamiento.
    if (bytesEsperados > MAXIMO - TAM_CABECERA_INDICE) {
        return false;
    }

    // Calculamos el tamaño total esperado.
    uint64_t tamanoEsperado =
        TAM_CABECERA_INDICE + bytesEsperados;

    // Nos desplazamos al final del archivo.
    archivo.seekg(0, std::ios::end);

    if (!archivo.good()) {
        return false;
    }

    // Obtenemos el tamaño real del archivo.
    std::streamoff tamanoArchivo = archivo.tellg();

    if (tamanoArchivo < 0) {
        return false;
    }

    // El tamaño real debe coincidir exactamente con el esperado.
    if (static_cast<uint64_t>(tamanoArchivo) != tamanoEsperado) {
        return false;
    }

    // Regresamos al inicio de los datos, después de la cabecera.
    archivo.seekg(
        static_cast<std::streamoff>(TAM_CABECERA_INDICE),
        std::ios::beg
    );

    if (!archivo.good()) {
        return false;
    }

    // Creamos estructuras temporales.
    // El índice actual no se modifica hasta validar la recuperación.
    std::vector<EntradaIndice> nuevasEntradas;
    std::vector<bool> nuevosActivos;
    std::vector<uint32_t> nuevasPosicionesLibres;
    std::vector<uint32_t> nuevaTabla1;
    std::vector<uint32_t> nuevaTabla2;





    // Reservamos memoria según las cantidades recuperadas.
    // Si alguna reserva falla, rechazamos la carga sin modificar
    // el índice que actualmente se encuentra en memoria.

    try {

        nuevasEntradas.resize(static_cast<size_t>(totalEntradas));
        nuevosActivos.resize(static_cast<size_t>(totalEntradas));

        nuevasPosicionesLibres.resize(static_cast<size_t>(totalLibres));

        nuevaTabla1.resize(static_cast<size_t>(capacidad1));
        nuevaTabla2.resize(static_cast<size_t>(capacidad2));

    } catch (const std::bad_alloc&) {

        return false;

    } catch (const std::length_error&) {

        return false;
    }


    // Recuperamos las entradas.
    for (EntradaIndice& entrada : nuevasEntradas) {

        if (!leerBinario(archivo, entrada.dni) ||
            !leerBinario(archivo, entrada.posicion)) {

            return false;
        }
    }

    // Recuperamos el estado de cada entrada.
    for (size_t i = 0; i < nuevosActivos.size(); i++) {

        uint8_t estado;

        if (!leerBinario(archivo, estado) || estado > 1) {
            return false;
        }

        nuevosActivos[i] = (estado == 1);
    }

    // Recuperamos las posiciones libres.
    for (uint32_t& indice : nuevasPosicionesLibres) {

        if (!leerBinario(archivo, indice)) {
            return false;
        }
    }

    // Recuperamos la primera tabla.
    for (uint32_t& indice : nuevaTabla1) {

        if (!leerBinario(archivo, indice)) {
            return false;
        }
    }

    // Recuperamos la segunda tabla.
    for (uint32_t& indice : nuevaTabla2) {

        if (!leerBinario(archivo, indice)) {
            return false;
        }
    }

    // Comprobamos que no existan datos adicionales inesperados.
    if (archivo.peek() != std::char_traits<char>::eof()) {
        return false;
    }

    // ======================================
    // VALIDACION DE LA ESTRUCTURA RECUPERADA
    // ======================================

    // Estado de cada entrada:
    // 0 = todavía no aparece en ninguna estructura.
    // 1 = aparece en una tabla hash.
    // 2 = aparece en la lista de posiciones libres.
    // Reservamos memoria para validar las entradas.
    // Si no hay memoria suficiente, rechazamos la recuperación.

    std::vector<uint8_t> estadoEntradas;

    try {

        estadoEntradas.resize(
            static_cast<size_t>(totalEntradas), 0
        );

    } catch (const std::bad_alloc&) {

        return false;

    } catch (const std::length_error&) {

        return false;
    }

    // Contamos las entradas activas encontradas en las tablas.
    size_t activasEncontradas = 0;

    // Función auxiliar para calcular la mezcla usando
    // las semillas recuperadas del archivo.
    auto mezclarTemporal = [](uint64_t valor) {

        valor += 0x9E3779B97F4A7C15ULL;

        valor = (valor ^ (valor >> 30))
            * 0xBF58476D1CE4E5B9ULL;

        valor = (valor ^ (valor >> 27))
            * 0x94D049BB133111EBULL;

        return valor ^ (valor >> 31);
    };

    
    // Validamos cada posición de la primera tabla.
    for (size_t i = 0; i < nuevaTabla1.size(); i++) {

        uint32_t indice = nuevaTabla1[i];

        if (indice == VACIO) {
            continue;
        }

        // El índice debe encontrarse dentro del vector de entradas.
        if (indice >= totalEntradas) {
            return false;
        }

        // Una entrada ubicada en una tabla debe estar activa.
        if (!nuevosActivos[indice] ||
            estadoEntradas[indice] != 0) {

            return false;
        }

        // Comprobamos que la entrada esté en su posición hash.
        uint64_t hash = mezclarTemporal(
            static_cast<uint64_t>(nuevasEntradas[indice].dni)
            ^ nuevaSemilla1
        );

        if (hash % capacidad1 != i) {
            return false;
        }

        // Comprobamos que el mismo DNI no esté duplicado
        // en la posición correspondiente de la segunda tabla.
        uint64_t hashAlternativo = mezclarTemporal(
            static_cast<uint64_t>(nuevasEntradas[indice].dni)
            ^ nuevaSemilla2
        );

        size_t posicionAlternativa = hashAlternativo % capacidad2;

        // Recuperamos la entrada ubicada en la posición alternativa.
        uint32_t indiceAlternativo = nuevaTabla2[posicionAlternativa];

        // Si existe una entrada en esa posición, validamos su índice.
        if (indiceAlternativo != VACIO) {

            // El índice debe estar dentro del vector de entradas.
            if (indiceAlternativo >= totalEntradas) {
                return false;
            }

            // Comprobamos que no exista el mismo DNI en ambas tablas.
            if (nuevasEntradas[indiceAlternativo].dni ==
                nuevasEntradas[indice].dni) {

                return false;
            }
        }

        // Marcamos la entrada como validada.
        estadoEntradas[indice] = 1;
        activasEncontradas++;
    }


    // Validamos cada posición de la segunda tabla.
    for (size_t i = 0; i < nuevaTabla2.size(); i++) {

        uint32_t indice = nuevaTabla2[i];

        if (indice == VACIO) {
            continue;
        }

        if (indice >= totalEntradas) {
            return false;
        }

        if (!nuevosActivos[indice] ||
            estadoEntradas[indice] != 0) {

            return false;
        }

        uint64_t hash = mezclarTemporal(
            static_cast<uint64_t>(nuevasEntradas[indice].dni)
            ^ nuevaSemilla2
        );

        if (hash % capacidad2 != i) {
            return false;
        }

        estadoEntradas[indice] = 1;
        activasEncontradas++;
    }

    // Comprobamos que todas las posiciones libres
    // correspondan a entradas inactivas.
    for (uint32_t indice : nuevasPosicionesLibres) {

        if (indice >= totalEntradas ||
            nuevosActivos[indice] ||
            estadoEntradas[indice] != 0) {

            return false;
        }

        estadoEntradas[indice] = 2;
    }

    // Comprobamos que todas las entradas estén representadas
    // correctamente en las tablas o en la lista de posiciones libres.
    for (size_t i = 0; i < estadoEntradas.size(); i++) {

        if (nuevosActivos[i]) {

            if (estadoEntradas[i] != 1) {
                return false;
            }

        } else {

            if (estadoEntradas[i] != 2) {
                return false;
            }
        }
    }

    // Verificamos la cantidad total de entradas activas.
    if (activasEncontradas != totalActivos) {
        return false;
    }

    // ======================================
    // APLICAR EL INDICE RECUPERADO
    // ======================================

    // Solo llegamos aquí si toda la estructura fue validada.
    entradas.swap(nuevasEntradas);
    activo.swap(nuevosActivos);
    posicionesLibres.swap(nuevasPosicionesLibres);
    tabla1.swap(nuevaTabla1);
    tabla2.swap(nuevaTabla2);

    semilla1 = nuevaSemilla1;
    semilla2 = nuevaSemilla2;

    cantidadActivos = static_cast<size_t>(totalActivos);

    return true;
}
