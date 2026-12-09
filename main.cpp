    // ==========================================
    // BIBLIOTECAS
    // ==========================================

    #include <iostream>
    #include <fstream>
    #include <string>
    #include <cstdint>
    #include <chrono>
    #include <limits>
    #include <exception>
    #include <utility>
    #include <filesystem> // Permite recuperar el tamaño anterior del archivo si ocurre un error.
    #include <system_error> // Permite manejar errores de las operaciones con archivos.
    #include <unordered_set> // Permite consultar rápidamente los DNI eliminados.
    #include <stdexcept>
    #include <new> // Permite manejar excepciones por falta de memoria.
    #include <limits>

    #include "Ciudadano.h"
    #include "CuckooHash.h"

    using namespace std;


    // ==========================================
    // CONFIGURACION DE ARCHIVOS
    // ==========================================

    // Archivo principal de ciudadanos.
    // Archivo principal definitivo de 33 millones de ciudadanos.
    const string RUTA_ARCHIVO = "datos/ciudadanos_33m.dat";

    // Archivo binario donde se almacenara el indice Cuckoo Hash.
    const string RUTA_INDICE = "datos/ciudadanos.idx";


    // Archivo auxiliar que almacena las posiciones físicas
    // de cada ciudadano dentro del archivo principal.
    const string RUTA_POSICIONES = "datos/ciudadanos_posiciones.idx";



    // Tamaño de la cabecera del archivo de ciudadanos.
    const uint64_t TAM_CABECERA = 20;

    // Archivo donde almacenaremos los DNI de ciudadanos eliminados.
    const string RUTA_BAJAS = "datos/ciudadanos_bajas.dat";

    // Archivo auxiliar que almacena los metadatos
    // del archivo principal de ciudadanos.
    const string RUTA_METADATOS = "datos/ciudadanos.meta";








    // ==========================================
    // LECTURA LITTLE-ENDIAN
    // ==========================================

    // Lee un entero de 32 bits almacenado en formato little-endian.
    bool leerUint32(ifstream& archivo, uint32_t& valor) {

        unsigned char bytes[4];

        if (!archivo.read(reinterpret_cast<char*>(bytes), 4)) {
            return false;
        }

        valor = 0;

        for (int i = 0; i < 4; i++) {
            valor |= static_cast<uint32_t>(bytes[i]) << (i * 8);
        }

        return true;
    }


    // Lee un entero de 64 bits almacenado en formato little-endian.
    bool leerUint64(ifstream& archivo, uint64_t& valor) {

        unsigned char bytes[8];

        if (!archivo.read(reinterpret_cast<char*>(bytes), 8)) {
            return false;
        }

        valor = 0;

        for (int i = 0; i < 8; i++) {
            valor |= static_cast<uint64_t>(bytes[i]) << (i * 8);
        }

        return true;
    }


    // ==========================================
    // LECTURA DE CADENAS
    // ==========================================

    // Lee una cadena completa desde el archivo binario.
    bool leerCadena(ifstream& archivo, string& texto) {

        uint32_t longitud;

        // Primero obtenemos la longitud de la cadena.
        if (!leerUint32(archivo, longitud)) {
            return false;
        }

        // Evitamos reservar una cantidad excesiva de memoria.
        if (longitud > 1024 * 1024) {
            return false;
        }

        // Reservamos espacio para almacenar el contenido.
        texto.resize(longitud);

        // Leemos los caracteres de la cadena.
        if (longitud > 0 &&
            !archivo.read(&texto[0], longitud)) {
            return false;
        }

        return true;
    }

    // ==========================================
    // ESCRITURA LITTLE-ENDIAN
    // ==========================================

    // Escribe un entero de 32 bits en formato little-endian.
    bool escribirUint32(ofstream& archivo, uint32_t valor) {

        unsigned char bytes[4];

        // Separamos el número en cuatro bytes.
        for (int i = 0; i < 4; i++) {
            bytes[i] = static_cast<unsigned char>(
                (valor >> (i * 8)) & 0xFF
            );
        }

        // Escribimos los cuatro bytes en el archivo.
        archivo.write(reinterpret_cast<const char*>(bytes), 4);

        return archivo.good();
    }


    // ==========================================
    // ESCRITURA LITTLE-ENDIAN DE 64 BITS
    // ==========================================

    // Escribe un entero de 64 bits en formato little-endian.
    bool escribirUint64(ofstream& archivo, uint64_t valor) {

        unsigned char bytes[8];

        // Separamos el número en ocho bytes.
        for (int i = 0; i < 8; i++) {

            bytes[i] = static_cast<unsigned char>(
                (valor >> (i * 8)) & 0xFF
            );
        }

        // Escribimos los ocho bytes en el archivo.
        archivo.write(
            reinterpret_cast<const char*>(bytes),
            8
        );

        return archivo.good();
    }



// ==========================================
// VALIDAR INDICE DE POSICIONES
// ==========================================

// Comprueba que el indice posicional exista
// y tenga exactamente ocho bytes por registro.
bool validarIndicePosiciones(uint64_t cantidadRegistros) {

    // Evitamos que el calculo del tamaño esperado
    // provoque un desbordamiento de uint64_t.
    if (cantidadRegistros > UINT64_MAX / sizeof(uint64_t)) {
        return false;
    }

    // Comprobamos que el archivo exista.
    if (!filesystem::exists(RUTA_POSICIONES)) {
        return false;
    }

    // Calculamos el tamaño esperado:
    // ocho bytes por cada registro fisico.
    uint64_t tamanoEsperado =
        cantidadRegistros * sizeof(uint64_t);

    // Obtenemos el tamaño real del indice.
    error_code error;

    uint64_t tamanoReal = filesystem::file_size(
        RUTA_POSICIONES,
        error
    );

    // El indice solo es valido si no hubo errores
    // y su tamaño coincide con el esperado.
    if (error || tamanoReal != tamanoEsperado) {
        return false;
    }

    return true;
}



// ==========================================
// LEER POSICION DE UN REGISTRO
// ==========================================

// Recupera la posicion en bytes de un registro fisico.
// El numero de registro comienza desde 1.
bool leerPosicionRegistro(
    uint64_t numeroRegistro,
    uint64_t cantidadRegistros,
    uint64_t& posicion
) {

    // Validamos que el numero de registro exista.
    // No se permiten registros con numeracion cero
    // ni numeros mayores a la cantidad total.
    if (numeroRegistro == 0 ||
        numeroRegistro > cantidadRegistros) {
        return false;
    }

    // Evitamos un posible desbordamiento al calcular
    // el desplazamiento dentro del indice.
    if (numeroRegistro - 1 >
        UINT64_MAX / sizeof(uint64_t)) {
        return false;
    }

    // Calculamos donde comienza la posicion solicitada.
    // Cada posicion ocupa exactamente ocho bytes.
    uint64_t desplazamiento =
        (numeroRegistro - 1) * sizeof(uint64_t);

    // Verificamos que el desplazamiento pueda
    // representarse mediante streamoff.
    if (desplazamiento >
        static_cast<uint64_t>(
            numeric_limits<streamoff>::max()
        )) {
        return false;
    }

    // Abrimos el indice posicional.
    ifstream archivo(
        RUTA_POSICIONES,
        ios::binary
    );

    if (!archivo.is_open()) {
        return false;
    }

    // Nos desplazamos hasta la posicion correspondiente.
    archivo.seekg(
        static_cast<streamoff>(desplazamiento),
        ios::beg
    );

    if (!archivo) {
        return false;
    }

    // Leemos la posicion almacenada en formato little-endian.
    if (!leerUint64(archivo, posicion)) {
        return false;
    }

    return true;
}



// ==========================================
// RECONSTRUIR INDICE DE POSICIONES
// ==========================================

// Reconstruye el indice auxiliar recorriendo el archivo
// principal, sin modificar ni reconstruir Cuckoo Hash.
bool construirIndicePosiciones() {

    // Abrimos el archivo principal de ciudadanos.
    ifstream archivo(RUTA_ARCHIVO, ios::binary);

    if (!archivo.is_open()) {
        cerr << "Error: no se pudo abrir el archivo principal.\n";
        return false;
    }

    // Leemos y verificamos la cabecera.
    char magia[8];
    uint32_t version;
    uint64_t cantidadRegistros;

    if (!archivo.read(magia, 8) ||
        string(magia, 8) != "CIUDAD01" ||
        !leerUint32(archivo, version) ||
        !leerUint64(archivo, cantidadRegistros) ||
        version != 1) {

        cerr << "Error: cabecera invalida al reconstruir posiciones.\n";
        return false;
    }

    // Obtenemos el tamaño fisico del archivo principal.
    error_code error;

    uint64_t tamanoArchivo = filesystem::file_size(
        RUTA_ARCHIVO,
        error
    );

    if (error || tamanoArchivo < TAM_CABECERA) {
        cerr << "Error: no se pudo obtener el tamaño del archivo.\n";
        return false;
    }

    // Creamos nuevamente el indice desde cero.
    ofstream indice(
        RUTA_POSICIONES,
        ios::binary | ios::trunc
    );

    if (!indice.is_open()) {
        cerr << "Error: no se pudo crear el indice de posiciones.\n";
        return false;
    }

    cout << "\nReconstruyendo indice de posiciones...\n";

    // Recorremos todos los registros fisicos.
    for (uint64_t i = 0; i < cantidadRegistros; i++) {

        // Obtenemos el inicio del registro actual.
        streampos posicionInicial = archivo.tellg();

        if (posicionInicial == streampos(-1)) {
            cerr << "Error al obtener la posicion del registro "
                 << i + 1 << ".\n";
            return false;
        }

        uint64_t posicion = static_cast<uint64_t>(
            static_cast<streamoff>(posicionInicial)
        );

        // Guardamos la posicion en el indice auxiliar.
        if (!escribirUint64(indice, posicion)) {
            cerr << "Error al guardar la posicion "
                 << i + 1 << ".\n";
            return false;
        }

        // Leemos los 13 campos del registro para avanzar
        // correctamente hasta el siguiente ciudadano.
        for (int campo = 0; campo < 13; campo++) {

            string contenido;

            if (!leerCadena(archivo, contenido)) {
                cerr << "Error al leer el campo "
                     << campo + 1 << " del registro "
                     << i + 1 << ".\n";
                return false;
            }
        }

        // Mostramos el progreso cada 500 mil registros.
        if ((i + 1) % 500000 == 0 ||
            i + 1 == cantidadRegistros) {

            cout << "Posiciones reconstruidas: "
                 << i + 1 << " / "
                 << cantidadRegistros << "\n";
        }
    }

    // Cerramos el indice para asegurar que se escribio todo.
    indice.close();

    if (indice.fail()) {
        cerr << "Error al cerrar el indice de posiciones.\n";
        return false;
    }

    // Validamos que tenga exactamente ocho bytes por registro.
    if (!validarIndicePosiciones(cantidadRegistros)) {
        cerr << "Error: el indice de posiciones no es valido.\n";
        return false;
    }

    cout << "Indice de posiciones reconstruido correctamente.\n";

    return true;
}




// ==========================================
// GUARDAR METADATOS DEL ARCHIVO PRINCIPAL
// ==========================================


bool guardarMetadatosArchivo() {

    // 1. OBTENER DATOS DEL ARCHIVO PRINCIPAL

    error_code error;

    uint64_t tamanoArchivo = filesystem::file_size(
        RUTA_ARCHIVO, error
    );

    if (error) {
        cerr << "No se pudo obtener el tamaño del archivo principal.\n";
        return false;
    }

    auto fechaModificacion = filesystem::last_write_time(
        RUTA_ARCHIVO, error
    );

    if (error) {
        cerr << "No se pudo obtener la fecha del archivo principal.\n";
        return false;
    }

    int64_t marcaTiempo = chrono::duration_cast<chrono::nanoseconds>(
        fechaModificacion.time_since_epoch()
    ).count();

    // 2. OBTENER DATOS DEL ARCHIVO DE BAJAS

    uint64_t tamanoBajas = filesystem::file_size(
        RUTA_BAJAS, error
    );

    if (error) {
        cerr << "No se pudo obtener el tamaño del archivo de bajas.\n";
        return false;
    }

    auto fechaBajas = filesystem::last_write_time(
        RUTA_BAJAS, error
    );

    if (error) {
        cerr << "No se pudo obtener la fecha del archivo de bajas.\n";
        return false;
    }

    int64_t marcaTiempoBajas =
        chrono::duration_cast<chrono::nanoseconds>(
            fechaBajas.time_since_epoch()
        ).count();

    // 3. CREAR EL ARCHIVO DE METADATOS

    ofstream archivo(
        RUTA_METADATOS,
        ios::binary | ios::trunc
    );

    if (!archivo.is_open()) {
        cerr << "No se pudo crear el archivo de metadatos.\n";
        return false;
    }

    // Firma del formato.
    archivo.write("CIUMETA1", 8);

    // Versión del nuevo formato.
    bool correcto = escribirUint32(archivo, 2);

    // Datos del archivo principal.
    correcto = correcto &&
        escribirUint64(archivo, tamanoArchivo);

    correcto = correcto &&
        escribirUint64(
            archivo,
            static_cast<uint64_t>(marcaTiempo)
        );

    // Datos del archivo de bajas.
    correcto = correcto &&
        escribirUint64(archivo, tamanoBajas);

    correcto = correcto &&
        escribirUint64(
            archivo,
            static_cast<uint64_t>(marcaTiempoBajas)
        );

    // Comprobar escritura y cierre.
    archivo.flush();

    correcto = correcto && archivo.good();

    archivo.close();

    correcto = correcto && !archivo.fail();

    if (!correcto) {
        cerr << "Error al guardar los metadatos.\n";
        return false;
    }

    return true;
}



// ==========================================
// VALIDAR METADATOS DEL ARCHIVO PRINCIPAL
// ==========================================

// Comprueba si el archivo principal conserva
// el mismo tamaño y fecha de modificación
// registrados en los metadatos.

bool validarMetadatosArchivo() {

    // 1. COMPROBAR QUE EXISTAN LOS METADATOS

    if (!filesystem::exists(RUTA_METADATOS)) {
        return false;
    }

    // 2. OBTENER DATOS ACTUALES

    error_code error;

    uint64_t tamanoActual = filesystem::file_size(
        RUTA_ARCHIVO, error
    );

    if (error) {
        return false;
    }

    auto fechaActual = filesystem::last_write_time(
        RUTA_ARCHIVO, error
    );

    if (error) {
        return false;
    }

    int64_t marcaTiempoActual =
        chrono::duration_cast<chrono::nanoseconds>(
            fechaActual.time_since_epoch()
        ).count();

    uint64_t tamanoBajasActual = filesystem::file_size(
        RUTA_BAJAS, error
    );

    if (error) {
        return false;
    }

    auto fechaBajasActual = filesystem::last_write_time(
        RUTA_BAJAS, error
    );

    if (error) {
        return false;
    }

    int64_t marcaTiempoBajasActual =
        chrono::duration_cast<chrono::nanoseconds>(
            fechaBajasActual.time_since_epoch()
        ).count();

    // 3. ABRIR Y VALIDAR LOS METADATOS

    ifstream archivo(RUTA_METADATOS, ios::binary);

    if (!archivo.is_open()) {
        return false;
    }

    // El nuevo formato ocupa exactamente 44 bytes.
    uint64_t tamanoMetadatos = filesystem::file_size(
        RUTA_METADATOS, error
    );

    if (error || tamanoMetadatos != 44) {
        return false;
    }

    char magia[8];

    if (!archivo.read(magia, 8) ||
        string(magia, 8) != "CIUMETA1") {
        return false;
    }

    uint32_t version;
    uint64_t tamanoGuardado;
    uint64_t marcaTiempoGuardada;
    uint64_t tamanoBajasGuardado;
    uint64_t marcaTiempoBajasGuardada;

    if (!leerUint32(archivo, version) ||
        !leerUint64(archivo, tamanoGuardado) ||
        !leerUint64(archivo, marcaTiempoGuardada) ||
        !leerUint64(archivo, tamanoBajasGuardado) ||
        !leerUint64(archivo, marcaTiempoBajasGuardada)) {
        return false;
    }

    // Solo aceptamos la nueva versión.
    if (version != 2) {
        return false;
    }

    // 4. COMPARAR LOS ARCHIVOS

    if (tamanoActual != tamanoGuardado ||
        static_cast<uint64_t>(marcaTiempoActual) != marcaTiempoGuardada ||
        tamanoBajasActual != tamanoBajasGuardado ||
        static_cast<uint64_t>(marcaTiempoBajasActual) != marcaTiempoBajasGuardada) {

        return false;
    }

    return true;
}



    // ==========================================
    // CARGAR ARCHIVO DE BAJAS
    // ==========================================

    // Lee los DNI eliminados desde el archivo de bajas.
    // Si el archivo todavía no existe, lo crea con su cabecera.
    bool cargarBajas(unordered_set<uint32_t>& bajas) {

        // Comprobamos si el archivo de bajas existe.
        if (!filesystem::exists(RUTA_BAJAS)) {

            // Creamos el archivo en modo binario.
            ofstream nuevoArchivo(
                RUTA_BAJAS,
                ios::binary | ios::trunc
            );

            if (!nuevoArchivo.is_open()) {
                cerr << "No se pudo crear el archivo de bajas.\n";
                return false;
            }

            // Escribimos el identificador del archivo.
            nuevoArchivo.write("BAJAS001", 8);

            // Escribimos la versión del formato.
            bool correcto = escribirUint32(nuevoArchivo, 1);

            // Inicialmente no existen DNI eliminados.
            correcto = correcto && escribirUint64(nuevoArchivo, 0);

            // Forzamos la escritura en disco.
            nuevoArchivo.flush();

            correcto = correcto && nuevoArchivo.good();

            // Cerramos el archivo.
            nuevoArchivo.close();

            correcto = correcto && !nuevoArchivo.fail();

            if (!correcto) {
                cerr << "Error al inicializar el archivo de bajas.\n";
                return false;
            }

            cout << "Archivo de bajas creado correctamente.\n";

            return true;
        }

        // --------------------------------------
        // LEER Y VALIDAR LA CABECERA
        // --------------------------------------

        ifstream archivo(RUTA_BAJAS, ios::binary);

        if (!archivo.is_open()) {
            cerr << "No se pudo abrir el archivo de bajas.\n";
            return false;
        }

        // Leemos el identificador.
        char magia[8];

        if (!archivo.read(magia, 8) ||
            string(magia, 8) != "BAJAS001") {

            cerr << "Identificador del archivo de bajas invalido.\n";
            return false;
        }

        uint32_t version;
        uint64_t cantidadDNI;

        // Recuperamos la versión y la cantidad de DNI almacenados.
        if (!leerUint32(archivo, version) ||
            !leerUint64(archivo, cantidadDNI)) {

            cerr << "No se pudo leer la cabecera de bajas.\n";
            return false;
        }

        // Comprobamos que el formato sea compatible.
        if (version != 1) {
            cerr << "Version del archivo de bajas incompatible.\n";
            return false;
        }

        // --------------------------------------
        // VALIDAR EL TAMAÑO DEL ARCHIVO
        // --------------------------------------

        // Cada DNI ocupa exactamente cuatro bytes.
        // La cabecera ocupa veinte bytes.
        // Evitamos que el cálculo del tamaño desborde uint64_t.
        if (cantidadDNI > (UINT64_MAX - 20) / 4) {
            cerr << "Cantidad de DNI invalida en el archivo de bajas.\n";
            return false;
            }

        // Calculamos el tamaño esperado después de validar el contador.
        uint64_t tamanoEsperado = 20 + cantidadDNI * 4;

        // Obtenemos el tamaño real del archivo.
        error_code error;

        uint64_t tamanoReal = filesystem::file_size(
            RUTA_BAJAS,
            error
        );

        if (error || tamanoReal != tamanoEsperado) {
            cerr << "El archivo de bajas tiene un tamano incorrecto.\n";
            return false;
        }

        // --------------------------------------
        // RECUPERAR LOS DNI ELIMINADOS
        // --------------------------------------

        // Utilizamos un conjunto temporal para evitar
        // modificar el conjunto original si ocurre un error.
        unordered_set<uint32_t> bajasTemporales;

        for (uint64_t i = 0; i < cantidadDNI; i++) {

            uint32_t dni;

            // Leemos un DNI de cuatro bytes.
            if (!leerUint32(archivo, dni)) {
                cerr << "Error al leer un DNI del archivo de bajas.\n";
                return false;
            }

            // Validamos que el valor corresponda a un DNI de ocho dígitos.
            // Se permiten valores menores a diez millones por los ceros iniciales.
            if (dni >= 100000000) {
                cerr << "Se encontro un DNI numerico invalido.\n";
                return false;
            }

            // Evitamos que un mismo DNI aparezca varias veces.
            if (!bajasTemporales.insert(dni).second) {
                cerr << "Se encontro un DNI duplicado en el archivo de bajas.\n";
                return false;
            }
        }

        // Reemplazamos el conjunto original únicamente si todo fue correcto.
        bajas.swap(bajasTemporales);

        cout << "DNI eliminados recuperados: "
            << bajas.size() << "\n";

        return true;
    }




// ==========================================
// REGISTRAR DNI ELIMINADO
// ==========================================

// Agrega un DNI al archivo de bajas y actualiza su contador.
// El conjunto en memoria se modifica únicamente si la operación
// de escritura en disco termina correctamente.
bool agregarBaja(
    uint32_t dni,
    unordered_set<uint32_t>& bajas
) {

    // --------------------------------------
    // 1. VALIDAR EL DNI
    // --------------------------------------

    // Un DNI de ocho dígitos convertido a entero
    // siempre debe ser menor que cien millones.
    if (dni >= 100000000) {
        cerr << "El DNI proporcionado no es valido.\n";
        return false;
    }

    // Comprobamos que el DNI no esté registrado previamente como baja.
    if (bajas.count(dni) > 0) {
        cout << "Este DNI ya se encuentra eliminado.\n";
        return false;
    }

    // --------------------------------------
    // 2. OBTENER LA CANTIDAD ACTUAL
    // --------------------------------------

    // Consultamos el tamaño actual del archivo.
    error_code error;

    uint64_t tamanoAnterior = filesystem::file_size(
        RUTA_BAJAS,
        error
    );

    if (error || tamanoAnterior < 20) {
        cerr << "No se pudo obtener el tamaño del archivo de bajas.\n";
        return false;
    }

    // Verificamos que los registros existentes ocupen
    // exactamente cuatro bytes cada uno después de la cabecera.
    if ((tamanoAnterior - 20) % 4 != 0) {
        cerr << "El archivo de bajas tiene una estructura incorrecta.\n";
        return false;
    }

    // Calculamos cuántos DNI existen actualmente
    // según el tamaño real del archivo.
    uint64_t cantidadAnterior = (tamanoAnterior - 20) / 4;

    // --------------------------------------
    // VALIDAR LA CABECERA DEL ARCHIVO
    // --------------------------------------

    ifstream archivoValidacion(RUTA_BAJAS, ios::binary);

    if (!archivoValidacion.is_open()) {
        cerr << "No se pudo abrir el archivo de bajas para validarlo.\n";
        return false;
    }

    // Leemos y comprobamos la firma del archivo.
    char magia[8];

    if (!archivoValidacion.read(magia, 8) ||
        string(magia, 8) != "BAJAS001") {

        cerr << "Identificador del archivo de bajas invalido.\n";
        return false;
    }

    // Leemos la versión y el contador almacenado.
    uint32_t versionArchivo;
    uint64_t cantidadAlmacenada;

    if (!leerUint32(archivoValidacion, versionArchivo) ||
        !leerUint64(archivoValidacion, cantidadAlmacenada)) {

        cerr << "No se pudo leer la cabecera del archivo de bajas.\n";
        return false;
    }

    // Comprobamos que la versión sea compatible.
    if (versionArchivo != 1) {
        cerr << "Version del archivo de bajas incompatible.\n";
        return false;
    }

    // Comparamos el contador almacenado con el tamaño real.
    if (cantidadAlmacenada != cantidadAnterior) {
        cerr << "El contador de bajas no coincide con el contenido del archivo.\n";
        return false;
    }

    archivoValidacion.close();




    // Evitamos desbordamientos al incrementar el contador.
    if (cantidadAnterior == UINT64_MAX) {
        cerr << "Se alcanzo el limite de registros de bajas.\n";
        return false;
    }

    uint64_t nuevaCantidad = cantidadAnterior + 1;

    // --------------------------------------
    // 3. AGREGAR EL DNI AL FINAL DEL ARCHIVO
    // --------------------------------------

    ofstream archivo(
        RUTA_BAJAS,
        ios::binary | ios::app
    );

    if (!archivo.is_open()) {
        cerr << "No se pudo abrir el archivo de bajas.\n";
        return false;
    }

    // Escribimos el DNI como un entero de 32 bits.
    bool escrituraCorrecta = escribirUint32(archivo, dni);

    // Forzamos la escritura en disco.
    archivo.flush();

    escrituraCorrecta = escrituraCorrecta && archivo.good();

    // Cerramos el archivo.
    archivo.close();

    escrituraCorrecta = escrituraCorrecta && !archivo.fail();





// Si la escritura falla, recuperamos el tamaño anterior.
    if (!escrituraCorrecta) {

    error_code errorRestauracion;

    filesystem::resize_file(
        RUTA_BAJAS,
        tamanoAnterior,
        errorRestauracion
    );

    cerr << "Error al escribir el DNI en el archivo de bajas.\n";

    // Si no se pudo recuperar el tamaño anterior,
    // detenemos el programa para evitar inconsistencias.
    if (errorRestauracion) {

        cerr << "\nERROR CRITICO: no se pudo restaurar "
             << "el archivo de bajas.\n";

        throw runtime_error(
            "Fallo al restaurar el archivo de bajas despues de escribir."
        );
    }

    cout << "Archivo de bajas restaurado correctamente.\n";

    return false;
}

    // --------------------------------------
    // 4. ACTUALIZAR LA CABECERA
    // --------------------------------------

    // Abrimos el archivo para modificar su contador.
    fstream archivoCabecera(
        RUTA_BAJAS,
        ios::binary | ios::in | ios::out
    );

    if (!archivoCabecera.is_open()) {

        // Si no podemos abrirlo, retiramos el DNI recién agregado.
        error_code errorRestauracion;

        filesystem::resize_file(
            RUTA_BAJAS,
            tamanoAnterior,
            errorRestauracion
        );

        cerr << "No se pudo abrir la cabecera del archivo de bajas.\n";

        // Comprobamos si fue posible recuperar el tamaño anterior.
        if (errorRestauracion) {

            cerr << "\nERROR CRITICO: no se pudo restaurar "
                << "el archivo de bajas.\n";

            throw runtime_error(
                "Fallo al restaurar el archivo de bajas despues de no poder abrir la cabecera."
            );
        }

        cout << "Archivo de bajas restaurado correctamente.\n";

        return false;
    }

    

    // La cantidad de DNI comienza en el byte 12.
    archivoCabecera.seekp(12, ios::beg);

    // Comprobamos que el cursor se haya ubicado correctamente.
    if (!archivoCabecera) {

        // Cerramos el archivo antes de intentar restaurarlo.
        archivoCabecera.close();

        error_code errorRestauracion;

        filesystem::resize_file(
            RUTA_BAJAS,
            tamanoAnterior,
            errorRestauracion
        );

        cerr << "No se pudo posicionar el cursor en la cabecera.\n";

        if (errorRestauracion) {

            cerr << "\nERROR CRITICO: no se pudo restaurar "
                << "el archivo de bajas.\n";

            throw runtime_error(
                "Fallo al restaurar el archivo de bajas despues de seekp."
            );
        }

        cout << "Archivo de bajas restaurado correctamente.\n";

        return false;
    }



    // Convertimos el nuevo contador a little-endian.
    unsigned char bytes[8];

    for (int i = 0; i < 8; i++) {
        bytes[i] = static_cast<unsigned char>(
            (nuevaCantidad >> (i * 8)) & 0xFF
        );
    }

    // Escribimos el nuevo contador.
    archivoCabecera.write(
        reinterpret_cast<const char*>(bytes),
        8
    );

    archivoCabecera.flush();

    bool cabeceraCorrecta = archivoCabecera.good();

    archivoCabecera.close();

    cabeceraCorrecta = cabeceraCorrecta && !archivoCabecera.fail();

    // --------------------------------------
    // 5. RECUPERAR SI FALLA LA CABECERA
    // --------------------------------------

    if (!cabeceraCorrecta) {

        // Intentamos restaurar el contador anterior.
        fstream restaurarCabecera(
            RUTA_BAJAS,
            ios::binary | ios::in | ios::out
        );

        bool contadorRestaurado = false;

        if (restaurarCabecera.is_open()) {

           // Nos posicionamos en el contador de la cabecera.
        restaurarCabecera.seekp(12, ios::beg);

        // Solo escribimos si el posicionamiento fue correcto.
        if (restaurarCabecera) {

            // Convertimos la cantidad anterior a little-endian.
            for (int i = 0; i < 8; i++) {
                bytes[i] = static_cast<unsigned char>(
                    (cantidadAnterior >> (i * 8)) & 0xFF
                );
            }

            // Restauramos el contador anterior.
            restaurarCabecera.write(
                reinterpret_cast<const char*>(bytes),
                8
            );

        }

            restaurarCabecera.flush();

            contadorRestaurado = restaurarCabecera.good();

            restaurarCabecera.close();

            contadorRestaurado =
                contadorRestaurado && !restaurarCabecera.fail();
        }

        // Retiramos el DNI agregado.
        error_code errorRestauracion;

        filesystem::resize_file(
            RUTA_BAJAS,
            tamanoAnterior,
            errorRestauracion
        );

        cerr << "No se pudo actualizar la cantidad de bajas.\n";

        
        if (!contadorRestaurado || errorRestauracion) {

            cerr << "\nERROR CRITICO: no se pudo restaurar "
                << "el archivo de bajas.\n";

            throw runtime_error(
                "Fallo durante la recuperacion del archivo de bajas."
            );
        }


        return false;
    }

    // --------------------------------------
    // 6. ACTUALIZAR EL CONJUNTO EN MEMORIA
    // --------------------------------------

    // Solo agregamos el DNI al conjunto después de guardar
    // correctamente tanto el registro como su contador.
    bajas.insert(dni);

    cout << "\nDNI registrado como baja correctamente.\n";

    return true;
}




    // ==========================================
    // ACTUALIZAR CANTIDAD DE REGISTROS
    // ==========================================

    // Modifica la cantidad de ciudadanos almacenada
    // en la cabecera del archivo principal.
    bool actualizarCantidadRegistros(uint64_t nuevaCantidad) {

        // Abrimos el archivo para lectura y escritura binaria.
        fstream archivo(
            RUTA_ARCHIVO,
            ios::binary | ios::in | ios::out
        );

        // Comprobamos que se haya abierto correctamente.
        if (!archivo.is_open()) {
            return false;
        }

        // La cantidad de registros comienza en el byte 12.
        archivo.seekp(12, ios::beg);

        if (!archivo) {
            return false;
        }

        // Convertimos la cantidad a ocho bytes little-endian.
        unsigned char bytes[8];

        for (int i = 0; i < 8; i++) {

            bytes[i] = static_cast<unsigned char>(
                (nuevaCantidad >> (i * 8)) & 0xFF
            );
        }

        // Actualizamos la cantidad en la cabecera.
        archivo.write(
            reinterpret_cast<const char*>(bytes),
            8
        );

       
        // Forzamos la escritura de los datos pendientes.
        archivo.flush();

        // Comprobamos que la escritura haya sido correcta.
        bool escrituraCorrecta = archivo.good();

        // Cerramos el archivo.
        archivo.close();

        // También verificamos que el cierre haya terminado correctamente.
        escrituraCorrecta = escrituraCorrecta && !archivo.fail();

        return escrituraCorrecta;
    }



    // ==========================================
    // ESCRITURA DE CADENAS
    // ==========================================

    // Escribe una cadena usando el mismo formato del archivo original.
    // Primero almacena su longitud y después sus caracteres.
    bool escribirCadena(ofstream& archivo, const string& texto) {

        // Comprobamos que la longitud pueda representarse con uint32_t.
        if (texto.size() > UINT32_MAX) {
            return false;
        }

        // Escribimos la longitud de la cadena.
        if (!escribirUint32(
            archivo,
            static_cast<uint32_t>(texto.size())
        )) {
            return false;
        }

        // Escribimos el contenido de la cadena.
        if (!texto.empty()) {
            archivo.write(
                texto.data(),
                static_cast<streamsize>(texto.size())
            );
        }

        return archivo.good();
    }


    // ==========================================
    // ESCRIBIR CIUDADANO COMPLETO
    // ==========================================

    // Guarda los trece campos del ciudadano en el orden original.
    bool escribirCiudadano(ofstream& archivo, const Ciudadano& ciudadano) {

        return
            escribirCadena(archivo, ciudadano.dni) &&
            escribirCadena(archivo, ciudadano.nombres) &&
            escribirCadena(archivo, ciudadano.apellidos) &&
            escribirCadena(archivo, ciudadano.nacionalidad) &&
            escribirCadena(archivo, ciudadano.lugarNacimiento) &&
            escribirCadena(archivo, ciudadano.departamento) &&
            escribirCadena(archivo, ciudadano.provincia) &&
            escribirCadena(archivo, ciudadano.ciudad) &&
            escribirCadena(archivo, ciudadano.distrito) &&
            escribirCadena(archivo, ciudadano.ubicacion) &&
            escribirCadena(archivo, ciudadano.telefono) &&
            escribirCadena(archivo, ciudadano.correo) &&
            escribirCadena(archivo, ciudadano.estadoCivil);
    }


 
// Salta una cadena sin almacenarla en memoria.
// Comprueba que el contenido exista dentro de los limites
// fisicos del archivo.
bool saltarCadena(
    ifstream& archivo,
    uint64_t tamanoArchivo
) {

    uint32_t longitud;

    // Leemos la longitud de la cadena.
    if (!leerUint32(archivo, longitud)) {
        return false;
    }

    // Validamos que la longitud sea razonable.
    if (longitud > 1024 * 1024) {
        return false;
    }

    // Obtenemos la posicion donde comienza el contenido.
    streampos posicionActual = archivo.tellg();

    if (posicionActual == streampos(-1)) {
        return false;
    }

    uint64_t posicion = static_cast<uint64_t>(
        static_cast<streamoff>(posicionActual)
    );

    // Comprobamos que la cadena no supere el final del archivo.
    if (posicion > tamanoArchivo ||
        longitud > tamanoArchivo - posicion) {
        return false;
    }

    // Avanzamos hasta el siguiente campo.
    archivo.seekg(
        static_cast<streamoff>(longitud),
        ios::cur
    );

    return static_cast<bool>(archivo);
}


    // ==========================================
    // LEER UN CIUDADANO COMPLETO
    // ==========================================

    // Recupera los 13 campos de un ciudadano desde el archivo.
    bool leerCiudadano(ifstream& archivo, Ciudadano& ciudadano) {

        return
            leerCadena(archivo, ciudadano.dni) &&
            leerCadena(archivo, ciudadano.nombres) &&
            leerCadena(archivo, ciudadano.apellidos) &&
            leerCadena(archivo, ciudadano.nacionalidad) &&
            leerCadena(archivo, ciudadano.lugarNacimiento) &&
            leerCadena(archivo, ciudadano.departamento) &&
            leerCadena(archivo, ciudadano.provincia) &&
            leerCadena(archivo, ciudadano.ciudad) &&
            leerCadena(archivo, ciudadano.distrito) &&
            leerCadena(archivo, ciudadano.ubicacion) &&
            leerCadena(archivo, ciudadano.telefono) &&
            leerCadena(archivo, ciudadano.correo) &&
            leerCadena(archivo, ciudadano.estadoCivil);
    }


    // ==========================================
    // MOSTRAR CIUDADANO
    // ==========================================

    // Presenta todos los datos recuperados del ciudadano.
    void mostrarCiudadano(const Ciudadano& c) {

        cout << "\n-------------------------------\n";
        cout << "DATOS DEL CIUDADANO\n";
        cout << "-------------------------------\n";

        cout << "DNI: " << c.dni << "\n";
        cout << "Nombres: " << c.nombres << "\n";
        cout << "Apellidos: " << c.apellidos << "\n";
        cout << "Nacionalidad: " << c.nacionalidad << "\n";
        cout << "Lugar de nacimiento: " << c.lugarNacimiento << "\n";
        cout << "Departamento: " << c.departamento << "\n";
        cout << "Provincia: " << c.provincia << "\n";
        cout << "Ciudad: " << c.ciudad << "\n";
        cout << "Distrito: " << c.distrito << "\n";
        cout << "Ubicacion: " << c.ubicacion << "\n";
        cout << "Telefono: " << c.telefono << "\n";
        cout << "Correo: " << c.correo << "\n";
        cout << "Estado civil: " << c.estadoCivil << "\n";

        cout << "-------------------------------\n";
    }


    // ==========================================
    // VALIDAR DNI
    // ==========================================

    // Comprueba que el DNI tenga exactamente ocho dígitos.
    bool validarDNI(const string& dni) {

        if (dni.size() != 8) {
            return false;
        }

        for (char caracter : dni) {

            if (caracter < '0' || caracter > '9') {
                return false;
            }
        }

        return true;
    }


    // ==========================================
    // CONVERTIR DNI A NUMERO
    // ==========================================

    // Convierte el DNI de texto a un entero de 32 bits.
    uint32_t convertirDNI(const string& dni) {

        uint32_t numero = 0;

        for (char caracter : dni) {
            numero = numero * 10 + (caracter - '0');
        }

        return numero;
    }



    // ==========================================
    // REGISTRAR NUEVO CIUDADANO
    // ==========================================

    // Registra un ciudadano en el archivo binario y actualiza
    // el índice Cuckoo Hash y la cantidad de registros.
    void registrarCiudadano(
        CuckooHash& estructura,
        uint64_t& cantidadRegistros,
        const unordered_set<uint32_t>& bajas
    ) {

        Ciudadano ciudadano;

        // --------------------------------------
        // 1. SOLICITAR LOS DATOS DEL CIUDADANO
        // --------------------------------------

        // Limpiamos el salto de línea pendiente del menú.
        cin.ignore(numeric_limits<streamsize>::max(), '\n');

        cout << "\n========================================\n";
        cout << "REGISTRAR NUEVO CIUDADANO\n";
        cout << "========================================\n";

        // Solicitamos los trece campos del ciudadano.
        cout << "DNI: ";
        getline(cin, ciudadano.dni);

        cout << "Nombres: ";
        getline(cin, ciudadano.nombres);

        cout << "Apellidos: ";
        getline(cin, ciudadano.apellidos);

        cout << "Nacionalidad: ";
        getline(cin, ciudadano.nacionalidad);

        cout << "Lugar de nacimiento: ";
        getline(cin, ciudadano.lugarNacimiento);

        cout << "Departamento: ";
        getline(cin, ciudadano.departamento);

        cout << "Provincia: ";
        getline(cin, ciudadano.provincia);

        cout << "Ciudad: ";
        getline(cin, ciudadano.ciudad);

        cout << "Distrito: ";
        getline(cin, ciudadano.distrito);

        cout << "Ubicacion: ";
        getline(cin, ciudadano.ubicacion);

        cout << "Telefono: ";
        getline(cin, ciudadano.telefono);

        cout << "Correo: ";
        getline(cin, ciudadano.correo);

        cout << "Estado civil: ";
        getline(cin, ciudadano.estadoCivil);

        // --------------------------------------
        // 2. VALIDAR LOS DATOS INGRESADOS
        // --------------------------------------

        // Comprobamos que la lectura de los datos haya sido correcta.
        if (cin.fail()) {

            cerr << "\nError al ingresar los datos.\n";

            cin.clear();

            return;
        }

        // El DNI debe contener exactamente ocho dígitos.
        if (!validarDNI(ciudadano.dni)) {

            cout << "\nError: el DNI debe contener exactamente 8 digitos.\n";

            return;
        }

        // Evitamos almacenar cadenas demasiado grandes.
        const size_t LONGITUD_MAXIMA = 1024 * 1024;

        const string* campos[] = {
            &ciudadano.dni,
            &ciudadano.nombres,
            &ciudadano.apellidos,
            &ciudadano.nacionalidad,
            &ciudadano.lugarNacimiento,
            &ciudadano.departamento,
            &ciudadano.provincia,
            &ciudadano.ciudad,
            &ciudadano.distrito,
            &ciudadano.ubicacion,
            &ciudadano.telefono,
            &ciudadano.correo,
            &ciudadano.estadoCivil
        };

        for (const string* campo : campos) {

            if (campo->size() > LONGITUD_MAXIMA) {

                cout << "\nError: uno de los campos supera el limite permitido.\n";

                return;
            }
        }

        // Convertimos el DNI a su representación numérica.
        uint32_t dniNumerico = convertirDNI(ciudadano.dni);

        // --------------------------------------
        // 3. COMPROBAR SI EL DNI FUE ELIMINADO
        // --------------------------------------

    // Consultamos si el DNI aparece en el conjunto de bajas.
    if (bajas.count(dniNumerico) > 0) {

    cout << "\nError: este DNI pertenece a un ciudadano "
         << "que fue eliminado anteriormente.\n";

    cout << "No se permite registrar nuevamente este DNI.\n";

    return;
    }











        // --------------------------------------
        // 3. COMPROBAR SI EL DNI YA EXISTE
        // --------------------------------------

        uint64_t posicionExistente;

        if (estructura.buscar(dniNumerico, posicionExistente)) {

            cout << "\nError: ya existe un ciudadano con ese DNI.\n";

            return;
        }




        // --------------------------------------
        // 3.5 VERIFICAR EL LIMITE DE REGISTROS
        // --------------------------------------

        // El sistema utiliza indices de 32 bits para identificar
        // las entradas de Cuckoo Hash.
        // Evitamos superar la cantidad maxima permitida.
        if (cantidadRegistros >= UINT32_MAX - 1) {

            cerr << "\nError: se alcanzo el limite maximo "
                << "de registros permitidos.\n";

            return;
        }


        // --------------------------------------
        // 4. OBTENER LA POSICION FINAL DEL ARCHIVO
        // --------------------------------------

        // Obtenemos el tamaño actual del archivo.
        // Esta posición será donde comenzará el nuevo registro.
        uint64_t posicionInicial;

        try {

            posicionInicial = filesystem::file_size(RUTA_ARCHIVO);

        }
        catch (const filesystem::filesystem_error& error) {

            cerr << "\nError al obtener el tamano del archivo: "
                << error.what() << "\n";

            return;
        }

        // --------------------------------------
        // 5. GUARDAR EL NUEVO CIUDADANO
        // --------------------------------------

        ofstream archivo(
            RUTA_ARCHIVO,
            ios::binary | ios::app
        );

        if (!archivo.is_open()) {

            cerr << "\nNo se pudo abrir el archivo de ciudadanos.\n";

            return;
        }

        // Escribimos los trece campos del ciudadano.
        bool escrituraCorrecta = escribirCiudadano(archivo, ciudadano);

        // Forzamos el envío de los datos al archivo.
        archivo.flush();

        escrituraCorrecta = escrituraCorrecta && archivo.good();

        // Cerramos el archivo.
        archivo.close();

        escrituraCorrecta = escrituraCorrecta && !archivo.fail();

        if (!escrituraCorrecta) {

        // Si la escritura falla, intentamos recuperar el tamaño anterior.
        error_code errorRestauracion;

        filesystem::resize_file(
            RUTA_ARCHIVO,
            posicionInicial,
            errorRestauracion
        );

        cerr << "\nError al guardar el ciudadano.\n";

        // Si no se puede restaurar el archivo, detenemos el sistema.
        if (errorRestauracion) {

            cerr << "\nERROR CRITICO: no se pudo restaurar "
                << "el archivo de ciudadanos.\n";

            throw runtime_error(
                "Fallo al restaurar el archivo despues de una escritura incompleta."
            );
        }

        cout << "Archivo de ciudadanos restaurado correctamente.\n";

        return;
    }


    // --------------------------------------
    // 6. INSERTAR EL DNI EN CUCKOO HASH
    // --------------------------------------

       
// --------------------------------------
// 6. INSERTAR EL DNI EN CUCKOO HASH
// --------------------------------------

// Intentamos insertar el DNI en la estructura.
// La operación puede lanzar una excepción si ocurre
// un problema durante la inserción o reconstrucción.

bool insercionCorrecta = false;

try {

    insercionCorrecta = estructura.insertar(
        dniNumerico,
        posicionInicial
    );

}
catch (...) {

    // Si ocurre una excepción, intentamos retirar
    // el ciudadano que acabamos de agregar al archivo.

    error_code errorRestauracion;

    filesystem::resize_file(
        RUTA_ARCHIVO,
        posicionInicial,
        errorRestauracion
    );

    cerr << "\nError inesperado al insertar en Cuckoo Hash.\n";

    if (errorRestauracion) {

        cerr << "ADVERTENCIA: no se pudo restaurar "
             << "el archivo de ciudadanos.\n";
    }
    else {

        cerr << "Archivo de ciudadanos restaurado correctamente.\n";
    }

    // Propagamos la excepción para que el programa
    // cierre y no continúe utilizando una estructura
    // cuyo estado podría no ser confiable.

    throw;
}

    // Si la inserción devuelve false, restauramos el archivo.
    if (!insercionCorrecta) {

        error_code errorRestauracion;

        filesystem::resize_file(
            RUTA_ARCHIVO,
            posicionInicial,
            errorRestauracion
        );

        cerr << "\nNo se pudo insertar el DNI en Cuckoo Hash.\n";

        // Si falla la restauración, no podemos continuar
        // porque el archivo podría quedar inconsistente.
        if (errorRestauracion) {

            cerr << "\nERROR CRITICO: no se pudo restaurar "
                << "el archivo de ciudadanos.\n";

            throw runtime_error(
                "Fallo al restaurar el archivo despues de una insercion fallida en Cuckoo Hash."
            );
        }

        cout << "Archivo de ciudadanos restaurado correctamente.\n";

        return;
    }

        
    // --------------------------------------
    // 7. ACTUALIZAR LA CABECERA
    // --------------------------------------

    uint64_t nuevaCantidad = cantidadRegistros + 1;

    // Intentamos actualizar la cantidad de registros
    // almacenada en la cabecera del archivo principal.

    if (!actualizarCantidadRegistros(nuevaCantidad)) {

        cerr << "\nError al actualizar la cantidad de registros.\n";

        // --------------------------------------
        // 7.1 RETIRAR EL DNI DEL INDICE EN MEMORIA
        // --------------------------------------

        // Como la operación no pudo completarse,
        // retiramos el ciudadano recién insertado.
        bool indiceRetirado = estructura.eliminar(dniNumerico);

        // --------------------------------------
        // 7.2 RESTAURAR EL CONTADOR ANTERIOR
        // --------------------------------------

        // Intentamos recuperar la cantidad que existía
        // antes de registrar al nuevo ciudadano.
        bool cabeceraRestaurada =
            actualizarCantidadRegistros(cantidadRegistros);

        // --------------------------------------
        // 7.3 RESTAURAR EL TAMAÑO DEL ARCHIVO
        // --------------------------------------

        // Eliminamos los bytes correspondientes al nuevo registro.
        error_code errorRestauracion;

        filesystem::resize_file(
            RUTA_ARCHIVO,
            posicionInicial,
            errorRestauracion
        );

        // --------------------------------------
        // 7.4 COMPROBAR LA RESTAURACION
        // --------------------------------------

        // Si alguna operación de recuperación falla,
        // no debemos continuar utilizando el sistema.
        if (!indiceRetirado ||
            !cabeceraRestaurada ||
            errorRestauracion) {

            cerr << "\nERROR CRITICO: no se pudo completar "
                << "la restauracion del registro.\n";

            throw runtime_error(
                "Fallo durante la recuperacion de registrarCiudadano."
            );
        }

        cout << "El archivo y el indice fueron restaurados correctamente.\n";

        return;
    }

       
        // --------------------------------------
        // 8. GUARDAR EL INDICE PERSISTENTE
        // --------------------------------------

        if (!estructura.guardarIndice(RUTA_INDICE)) {

            cerr << "\nError al guardar el indice persistente.\n";

            // --------------------------------------
            // 8.1 RETIRAR EL DNI DEL INDICE EN MEMORIA
            // --------------------------------------

            // Revertimos la inserción del nuevo ciudadano.
            bool indiceRetirado = estructura.eliminar(dniNumerico);

            // --------------------------------------
            // 8.2 RESTAURAR LA CABECERA
            // --------------------------------------

            // Recuperamos la cantidad anterior de registros.
            bool cabeceraRestaurada =
                actualizarCantidadRegistros(cantidadRegistros);

            // --------------------------------------
            // 8.3 RESTAURAR EL ARCHIVO PRINCIPAL
            // --------------------------------------

            // Eliminamos el registro que se había agregado.
            error_code errorRestauracion;

            filesystem::resize_file(
                RUTA_ARCHIVO,
                posicionInicial,
                errorRestauracion
            );

            // --------------------------------------
            // 8.4 RESTAURAR EL INDICE PERSISTENTE
            // --------------------------------------

            // Guardamos nuevamente el índice, esta vez sin
            // el ciudadano que acabamos de retirar.
            bool indicePersistenteRestaurado = false;

            if (indiceRetirado) {

                indicePersistenteRestaurado =
                    estructura.guardarIndice(RUTA_INDICE);
            }

            // --------------------------------------
            // 8.5 COMPROBAR LA RECUPERACION
            // --------------------------------------

            // Si alguna operación falla, detenemos el sistema.
            // No debemos continuar con información inconsistente.

            if (!indiceRetirado ||
                !cabeceraRestaurada ||
                errorRestauracion ||
                !indicePersistenteRestaurado) {

                cerr << "\nERROR CRITICO: no se pudo completar "
                    << "la restauracion del registro.\n";

                throw runtime_error(
                    "Fallo al recuperar el archivo y el indice persistente."
                );
            }

            cout << "Archivo principal restaurado correctamente.\n";
            cout << "Cabecera restaurada correctamente.\n";
            cout << "Indice persistente restaurado correctamente.\n";

            return;
        }


        // --------------------------------------
        // 9. CONFIRMAR EL REGISTRO
        // --------------------------------------

        
        // Actualizamos el contador que utiliza el programa en memoria.
        cantidadRegistros = nuevaCantidad;

        // Actualizamos los metadatos del archivo principal.
        bool metadatosGuardados = guardarMetadatosArchivo();

        if (!metadatosGuardados) {

            cerr << "\nADVERTENCIA: el ciudadano fue registrado, "
                << "pero no se pudieron guardar los metadatos.\n";

            // Eliminamos el índice persistente para evitar
            // recuperar información que no tenga metadatos válidos.
            error_code error;
            filesystem::remove(RUTA_INDICE, error);

            cout << "El indice se reconstruira en el siguiente inicio.\n";

        } else {

            cout << "Metadatos actualizados correctamente.\n";
        }





        // --------------------------------------
        // 8.5. ACTUALIZAR INDICE DE POSICIONES
        // --------------------------------------

        // Comprobamos que el indice tenga las posiciones
        // correspondientes a los registros anteriores.
        bool posicionAgregada = false;

        if (validarIndicePosiciones(cantidadRegistros - 1)) {

            // Abrimos el indice en modo append para conservar
            // las posiciones anteriores y agregar la nueva.
            ofstream archivoPosiciones(
                RUTA_POSICIONES,
                ios::binary | ios::app
            );

            if (archivoPosiciones.is_open()) {

                // Guardamos el desplazamiento del nuevo ciudadano.
                posicionAgregada = escribirUint64(
                    archivoPosiciones,
                    posicionInicial
                );

                archivoPosiciones.flush();

                posicionAgregada =
                    posicionAgregada && archivoPosiciones.good();

                archivoPosiciones.close();

                posicionAgregada =
                    posicionAgregada && !archivoPosiciones.fail();
            }
        }

        // Si no se pudo agregar la posición o el indice anterior
        // no era valido, lo reconstruimos con todos los registros.
        if (!posicionAgregada) {

            cout << "\nReconstruyendo indice de posiciones...\n";

            if (!construirIndicePosiciones()) {

                cerr << "\nERROR CRITICO: no se pudo actualizar "
                     << "el indice de posiciones.\n";

                throw runtime_error(
                    "Fallo al actualizar el indice de posiciones."
                );
            }
        }

        cout << "Indice de posiciones actualizado correctamente.\n";

        cout << "\n========================================\n";
        cout << "CIUDADANO REGISTRADO CORRECTAMENTE\n";
        cout << "========================================\n";

        cout << "DNI: " << ciudadano.dni << "\n";

        cout << "Posicion en el archivo: "
            << posicionInicial << "\n";

        cout << "Total de ciudadanos: "
            << cantidadRegistros << "\n";

        if (metadatosGuardados) {
        cout << "Indice persistente actualizado correctamente.\n";
    }
    }



        // ==========================================
        // CONSTRUIR INDICE CUCKOO HASH
        // ==========================================

        // Recorre el archivo original e inserta cada DNI
        // junto con la posición de su registro en el archivo.
        // Construye el índice Cuckoo Hash utilizando únicamente
        // los ciudadanos que no aparecen en el conjunto de bajas.
        bool cargarCiudadanos(
            CuckooHash& estructura,
            const unordered_set<uint32_t>& bajas
        ) {

        ifstream archivo(RUTA_ARCHIVO, ios::binary);

        if (!archivo.is_open()) {

            cerr << "Error: no se pudo abrir el archivo.\n";

            return false;
        }

        // --------------------------------------
        // LEER CABECERA
        // --------------------------------------

        char magia[8];

        if (!archivo.read(magia, 8) ||
            string(magia, 8) != "CIUDAD01") {

            cerr << "Cabecera invalida.\n";

            return false;
        }

        uint32_t version;
        uint64_t cantidadRegistros;

        if (!leerUint32(archivo, version) ||
            !leerUint64(archivo, cantidadRegistros)) {

            cerr << "Error al leer la cabecera.\n";

            return false;
        }

        if (version != 1 || cantidadRegistros >= UINT32_MAX) {

            cerr << "Version o cantidad de registros incompatible.\n";

            return false;
        }



        // --------------------------------------
        // OBTENER TAMAÑO FISICO DEL ARCHIVO
        // --------------------------------------

        // Obtenemos el tamaño real del archivo de ciudadanos.
        error_code error;

        uint64_t tamanoArchivo = filesystem::file_size(
            RUTA_ARCHIVO,
            error
        );

        // Comprobamos que se haya podido obtener el tamaño.
        if (error || tamanoArchivo < TAM_CABECERA) {

            cerr << "Error: no se pudo obtener el tamaño "
                << "del archivo de ciudadanos.\n";

            return false;
        }

        cout << "\n========================================\n";
        cout << "CONSTRUYENDO INDICE CUCKOO HASHING\n";
        cout << "========================================\n";

        cout << "Registros declarados: "
            << cantidadRegistros << "\n\n";

        auto inicio = chrono::steady_clock::now();



        // Creamos una copia del conjunto de bajas.
        // Cada DNI encontrado en el archivo principal
        // será retirado de este conjunto.
        unordered_set<uint32_t> bajasPendientes;

        try {

            bajasPendientes = bajas;

        } catch (const bad_alloc&) {

            cerr << "Error: memoria insuficiente para validar "
                << "los DNI de bajas.\n";

            return false;
        }



        // --------------------------------------
        // CREAR INDICE DE POSICIONES
        // --------------------------------------

        // Abrimos el archivo auxiliar para guardar las posiciones.
        // trunc permite reconstruirlo desde cero.
        ofstream archivoPosiciones(
            RUTA_POSICIONES,
            ios::binary | ios::trunc
        );

        // Comprobamos que se haya podido crear.
        if (!archivoPosiciones.is_open()) {

            cerr << "Error: no se pudo crear el indice de posiciones.\n";

            return false;
        }






        // --------------------------------------
        // RECORRER REGISTROS
        // --------------------------------------

        for (uint64_t i = 0; i < cantidadRegistros; i++) {

            // Guardamos la posición inicial del registro.
            streampos posicionInicial = archivo.tellg();

            if (posicionInicial == streampos(-1)) {

                cerr << "Error al obtener posicion del registro.\n";

                return false;
            }

            uint64_t posicion = static_cast<uint64_t>(
                static_cast<streamoff>(posicionInicial)
            );


        // Guardamos la posición física del registro.
        // Cada posición ocupa 8 bytes (uint64_t).
        if (!escribirUint64(archivoPosiciones, posicion)) {

            cerr << "Error al guardar la posicion del registro "
                << i + 1 << ".\n";

            archivoPosiciones.close();

            return false;
        }


            // Leemos solamente el DNI.
            string dni;

            if (!leerCadena(archivo, dni)) {

                cerr << "Error al leer DNI del registro "
                    << i + 1 << ".\n";

                return false;
            }

            // Verificamos que el DNI tenga ocho dígitos.
            if (!validarDNI(dni)) {

                cerr << "DNI invalido en registro "
                    << i + 1 << ": " << dni << "\n";

                return false;
            }

            // Convertimos el DNI a número.
            uint32_t dniNumerico = convertirDNI(dni);

            // Saltamos los otros doce campos sin almacenarlos.
            for (int campo = 0; campo < 12; campo++) {

                if (!saltarCadena(archivo, tamanoArchivo)) {

                    cerr << "Error al saltar campos del registro "
                        << i + 1 << ".\n";

                    return false;
                }
            }

    // --------------------------------------
    // VERIFICAR SI EL CIUDADANO FUE ELIMINADO
    // --------------------------------------

    // Intentamos retirar el DNI del conjunto de bajas pendientes.
    if (bajasPendientes.erase(dniNumerico) == 0) {

        // Si no estaba pendiente, el ciudadano está activo.
        // Lo insertamos en Cuckoo Hash.
        if (!estructura.insertar(dniNumerico, posicion)) {

            cerr << "DNI duplicado: " << dni << "\n";

            return false;
        }
    }

            // Mostramos el progreso cada 500 mil registros.
            if ((i + 1) % 500000 == 0 ||
                i + 1 == cantidadRegistros) {

                cout << "Cargados: "
                    << i + 1 << " / "
                    << cantidadRegistros << "\n";
            }
        }



        // --------------------------------------
        // CERRAR Y VERIFICAR INDICE DE POSICIONES
        // --------------------------------------

        // Cerramos el archivo para asegurar que se escriban
        // todos los datos pendientes en disco.
        archivoPosiciones.close();

        if (archivoPosiciones.fail()) {

            cerr << "Error al cerrar el indice de posiciones.\n";

            return false;
        }

        // Cada registro debe tener una posicion de 8 bytes.
        uint64_t tamanoEsperado =
            cantidadRegistros * sizeof(uint64_t);

        // Obtenemos el tamaño real del indice generado.
        error_code errorPosiciones;

        uint64_t tamanoPosiciones = filesystem::file_size(
            RUTA_POSICIONES,
            errorPosiciones
        );

        // Comprobamos que el indice tenga exactamente
        // una posicion por cada registro del archivo principal.
        if (errorPosiciones ||
            tamanoPosiciones != tamanoEsperado) {

            cerr << "Error: el indice de posiciones esta incompleto.\n";

            return false;
        }

        cout << "Indice de posiciones generado correctamente.\n";

        cout << "Posiciones almacenadas: "
             << cantidadRegistros << "\n";

        cout << "Tamaño del indice: "
             << tamanoPosiciones / (1024.0 * 1024.0)
             << " MB\n";






        // --------------------------------------
        // VERIFICAR QUE TODAS LAS BAJAS EXISTAN
        // --------------------------------------

        // Si todavía quedan DNI pendientes,
        // significa que no aparecen en el archivo principal.
        if (!bajasPendientes.empty()) {

            cerr << "Error: existen DNI en el archivo de bajas "
                << "que no aparecen en el archivo principal.\n";

            return false;
        }


        // --------------------------------------
        // VERIFICAR FINAL EXACTO DEL ARCHIVO
        // --------------------------------------

        // Limpiamos posibles indicadores de estado del flujo.
        archivo.clear();

        // Nos desplazamos hasta el final físico del archivo.
        archivo.seekg(0, ios::end);

        // Obtenemos la posición final.
        streampos posicionFinal = archivo.tellg();

        // Comprobamos que el archivo termine exactamente
        // donde debería terminar después de leer sus registros.
        if (posicionFinal == streampos(-1) ||
            static_cast<uint64_t>(
                static_cast<streamoff>(posicionFinal)
            ) != tamanoArchivo) {

            cerr << "Error: el archivo contiene bytes sobrantes "
                 << "o registros incompletos.\n";

            return false;
        }


        auto fin = chrono::steady_clock::now();

        chrono::duration<double> tiempo = fin - inicio;

        cout << "\n========================================\n";
        cout << "CONSTRUCCION COMPLETADA\n";
        cout << "========================================\n";

        cout << "Ciudadanos indexados: "
            << estructura.cantidad() << "\n";

        cout << "Capacidad por tabla: "
            << estructura.capacidadPorTabla() << "\n";

        cout << "Tiempo de construccion: "
            << tiempo.count() << " segundos\n";

        return true;
    }





// ==========================================
// VALIDAR INDICE CUCKOO HASH RECUPERADO
// ==========================================

// Comprueba que cada DNI activo del archivo principal
// exista en el índice y tenga su posición correcta.
bool validarIndiceRecuperado(
    const CuckooHash& estructura,
    const unordered_set<uint32_t>& bajas
) {

    ifstream archivo(RUTA_ARCHIVO, ios::binary);

    if (!archivo.is_open()) {
        cerr << "Error: no se pudo abrir el archivo para validar el indice.\n";
        return false;
    }

    // --------------------------------------
    // 1. LEER Y VALIDAR LA CABECERA
    // --------------------------------------

    char magia[8];
    uint32_t version;
    uint64_t cantidadRegistros;

    if (!archivo.read(magia, 8) ||
        string(magia, 8) != "CIUDAD01" ||
        !leerUint32(archivo, version) ||
        !leerUint64(archivo, cantidadRegistros) ||
        version != 1) {

        cerr << "Error: cabecera invalida durante la validacion.\n";
        return false;
    }

    // --------------------------------------
    // 2. OBTENER TAMAÑO DEL ARCHIVO
    // --------------------------------------

    error_code error;

    uint64_t tamanoArchivo = filesystem::file_size(
        RUTA_ARCHIVO,
        error
    );

    if (error || tamanoArchivo < TAM_CABECERA) {
        cerr << "Error al obtener el tamaño del archivo.\n";
        return false;
    }

    cout << "\nValidando DNI y posiciones del indice...\n";

    // --------------------------------------
    // 3. RECORRER TODOS LOS REGISTROS
    // --------------------------------------

    uint64_t ciudadanosValidados = 0;
    uint64_t bajasEncontradas = 0;
    
    for (uint64_t i = 0; i < cantidadRegistros; i++) {

        // Guardamos la posición real del registro.
        streampos posicionInicial = archivo.tellg();

        if (posicionInicial == streampos(-1)) {
            cerr << "Error al obtener la posicion del registro.\n";
            return false;
        }

        uint64_t posicionReal = static_cast<uint64_t>(
            static_cast<streamoff>(posicionInicial)
        );

        // Leemos el DNI.
        string dni;

        if (!leerCadena(archivo, dni) || !validarDNI(dni)) {
            cerr << "DNI invalido en el registro " << i + 1 << ".\n";
            return false;
        }

        uint32_t dniNumerico = convertirDNI(dni);

        // Saltamos los otros doce campos.
        for (int campo = 0; campo < 12; campo++) {

            if (!saltarCadena(archivo, tamanoArchivo)) {
                cerr << "Error al leer los campos del registro "
                     << i + 1 << ".\n";
                return false;
            }
        }

       // Comprobamos si el ciudadano fue eliminado.
        if (bajas.count(dniNumerico) > 0) {

            // Registramos que este DNI de baja
            // sí existe en el archivo principal.
            bajasEncontradas++;

        } else {

            uint64_t posicionIndice;

            // Comprobamos que el DNI exista y tenga la posición correcta.
            if (!estructura.buscar(dniNumerico, posicionIndice)) {

                cerr << "\nError: DNI no encontrado en el indice: "
                    << dni << "\n";

                return false;
            }

            if (posicionIndice != posicionReal) {

                cerr << "\nError: posicion incorrecta para el DNI: "
                    << dni << "\n";

                return false;
            }

            ciudadanosValidados++;
        }

        // Mostrar progreso cada 500 mil registros.
        if ((i + 1) % 500000 == 0 ||
            i + 1 == cantidadRegistros) {

            cout << "Validados: " << i + 1
                 << " / " << cantidadRegistros << "\n";
        }
    }

    // --------------------------------------
    // VERIFICAR FINAL EXACTO DEL ARCHIVO
    // --------------------------------------

    // Limpiamos posibles indicadores del flujo.
    archivo.clear();

    // Nos desplazamos hasta el final físico del archivo.
    archivo.seekg(0, ios::end);

    // Obtenemos la posición final.
    streampos posicionFinal = archivo.tellg();

    // Comprobamos que no existan bytes sobrantes.
    if (posicionFinal == streampos(-1) ||
        static_cast<uint64_t>(
            static_cast<streamoff>(posicionFinal)
        ) != tamanoArchivo) {

        cerr << "\nError: el archivo contiene bytes sobrantes "
            << "o registros incompletos.\n";

        return false;
    }


    // --------------------------------------
    // 4. COMPROBAR CANTIDAD FINAL
    // --------------------------------------

    // Comprobamos que todos los DNI del archivo de bajas
    // correspondan a ciudadanos existentes.
    if (bajasEncontradas != bajas.size()) {

        cerr << "\nError: existen DNI en el archivo de bajas "
            << "que no aparecen en el archivo principal.\n";

        return false;
    }



    if (ciudadanosValidados != estructura.cantidad()) {

        cerr << "\nError: la cantidad de ciudadanos validados "
             << "no coincide con el indice.\n";

        return false;
    }

    cout << "\nIndice persistente validado correctamente.\n";
    cout << "Ciudadanos comprobados: "
         << ciudadanosValidados << "\n";

    return true;
}





// ==========================================
// BUSCAR CIUDADANO POR NUMERO DE REGISTRO
// ==========================================

// Busca un ciudadano utilizando su numero de registro fisico.
// La numeracion comienza desde 1.
void buscarCiudadanoPorRegistro(
    uint64_t cantidadRegistros,
    const unordered_set<uint32_t>& bajas
) {

    uint64_t numeroRegistro;

    cout << "\nIngrese el numero de registro: ";

    if (!(cin >> numeroRegistro)) {

        cin.clear();

        cin.ignore(
            numeric_limits<streamsize>::max(),
            '\n'
        );

        cout << "\nIngrese un numero valido.\n";

        return;
    }

    // --------------------------------------
    // 1. RECUPERAR LA POSICION DEL REGISTRO
    // --------------------------------------

    uint64_t posicionArchivo;

    auto inicio = chrono::steady_clock::now();

    bool encontrado = leerPosicionRegistro(
        numeroRegistro,
        cantidadRegistros,
        posicionArchivo
    );

    auto fin = chrono::steady_clock::now();

    chrono::duration<double, micro> tiempoBusqueda = fin - inicio;

    if (!encontrado) {

        cout << "\nEl numero de registro no existe.\n";

        return;
    }

    // --------------------------------------
    // 2. ABRIR EL ARCHIVO PRINCIPAL
    // --------------------------------------

    ifstream archivo(RUTA_ARCHIVO, ios::binary);

    if (!archivo.is_open()) {

        cerr << "\nNo se pudo abrir el archivo de ciudadanos.\n";

        return;
    }

    // Verificamos que la posicion pueda representarse
    // mediante el tipo utilizado por seekg.
    if (posicionArchivo >
        static_cast<uint64_t>(
            numeric_limits<streamoff>::max()
        )) {

        cerr << "\nLa posicion del registro es demasiado grande.\n";

        return;
    }

    // --------------------------------------
    // 3. UBICARSE EN EL REGISTRO
    // --------------------------------------

    archivo.seekg(
        static_cast<streamoff>(posicionArchivo),
        ios::beg
    );

    if (!archivo) {

        cerr << "\nError al posicionarse en el archivo.\n";

        return;
    }

    // --------------------------------------
    // 4. RECUPERAR LOS DATOS DEL CIUDADANO
    // --------------------------------------

    Ciudadano ciudadano;

    if (!leerCiudadano(archivo, ciudadano)) {

        cerr << "\nError al recuperar los datos del ciudadano.\n";

        return;
    }

    // Verificamos que el DNI recuperado tenga un formato valido.
    if (!validarDNI(ciudadano.dni)) {

        cerr << "\nEl registro contiene un DNI invalido.\n";

        return;
    }

    // Convertimos el DNI para consultar el archivo de bajas.
    uint32_t dniNumerico = convertirDNI(ciudadano.dni);

    // --------------------------------------
    // 5. MOSTRAR EL RESULTADO
    // --------------------------------------

    cout << "\n========================================\n";
    cout << "REGISTRO ENCONTRADO\n";
    cout << "========================================\n";

    cout << "Numero de registro: " << numeroRegistro << "\n";
    cout << "Posicion fisica: " << posicionArchivo << " bytes\n";

    // Comprobamos si el ciudadano fue eliminado.
    if (bajas.count(dniNumerico) > 0) {

        cout << "Estado del registro: ELIMINADO\n";

    } else {

        cout << "Estado del registro: ACTIVO\n";
    }

    // Mostramos los trece campos del ciudadano.
    mostrarCiudadano(ciudadano);

    cout << "\nTiempo de busqueda por registro: "
         << tiempoBusqueda.count()
         << " microsegundos\n";
}





    // ==========================================
    // BUSCAR CIUDADANO
    // ==========================================

    // Busca un DNI en el índice y recupera el registro original.
    void buscarCiudadano(const CuckooHash& estructura) {

        string dni;

        cout << "\nIngrese el DNI: ";
        cin >> dni;

        // Validamos el formato del DNI.
        if (!validarDNI(dni)) {

            cout << "El DNI debe contener exactamente 8 digitos.\n";

            return;
        }

        uint32_t dniNumerico = convertirDNI(dni);

        uint64_t posicionArchivo;

        // --------------------------------------
        // MEDIR BUSQUEDA EN CUCKOO HASH
        // --------------------------------------

        auto inicio = chrono::steady_clock::now();

        bool encontrado = estructura.buscar(
            dniNumerico,
            posicionArchivo
        );

        auto fin = chrono::steady_clock::now();

        chrono::duration<double, micro> tiempoBusqueda = fin - inicio;

        if (!encontrado) {

            cout << "\nNo existe un ciudadano con ese DNI.\n";

            cout << "Tiempo de busqueda en Cuckoo Hash: "
                << tiempoBusqueda.count()
                << " microsegundos\n";

            return;
        }

        // --------------------------------------
        // RECUPERAR REGISTRO DESDE DISCO
        // --------------------------------------

        ifstream archivo(RUTA_ARCHIVO, ios::binary);

        if (!archivo.is_open()) {

            cerr << "No se pudo abrir el archivo de ciudadanos.\n";

            return;
        }

        // Nos posicionamos directamente en el registro encontrado.
        archivo.seekg(
            static_cast<streamoff>(posicionArchivo),
            ios::beg
        );

        if (!archivo) {

            cerr << "Error al posicionarse en el archivo.\n";

            return;
        }

        Ciudadano ciudadano;

    // Leemos los trece campos del ciudadano.
    if (!leerCiudadano(archivo, ciudadano)) {

        cerr << "Error al recuperar los datos del ciudadano.\n";

        return;
    }

    // Verificamos que el DNI recuperado coincida
    // con el DNI solicitado por el usuario.
    if (ciudadano.dni != dni) {

        cerr << "\nERROR: el DNI recuperado no coincide "
            << "con el DNI solicitado.\n";

        cerr << "No se mostraran datos incorrectos.\n";

        return;
    }

    cout << "\nCiudadano encontrado.\n";

        mostrarCiudadano(ciudadano);

        cout << "\nTiempo de busqueda en Cuckoo Hash: "
            << tiempoBusqueda.count()
            << " microsegundos\n";
    }



// ==========================================
// ELIMINAR CIUDADANO
// ==========================================

// Registra la baja de un ciudadano y lo elimina
// de la estructura Cuckoo Hash.
bool eliminarCiudadano(
    CuckooHash& estructura,
    unordered_set<uint32_t>& bajas
) {

    string dni;

    // --------------------------------------
    // 1. SOLICITAR Y VALIDAR EL DNI
    // --------------------------------------

    cout << "\n========================================\n";
    cout << "ELIMINAR CIUDADANO\n";
    cout << "========================================\n";

    cout << "Ingrese el DNI del ciudadano: ";
    cin >> dni;

    // Comprobamos que el DNI tenga ocho dígitos.
    if (!validarDNI(dni)) {

        cout << "\nError: el DNI debe contener exactamente 8 digitos.\n";

        return true;
    }

    // Convertimos el DNI a su representación numérica.
    uint32_t dniNumerico = convertirDNI(dni);

    // --------------------------------------
    // 2. COMPROBAR SI YA FUE ELIMINADO
    // --------------------------------------

    if (bajas.count(dniNumerico) > 0) {

        cout << "\nEste ciudadano ya fue eliminado anteriormente.\n";

        return true;
    }

    // --------------------------------------
    // 3. COMPROBAR SI EL CIUDADANO EXISTE
    // --------------------------------------

    uint64_t posicionArchivo;

    if (!estructura.buscar(dniNumerico, posicionArchivo)) {

        cout << "\nNo existe un ciudadano activo con ese DNI.\n";

        return true;
    }

    // --------------------------------------
    // 4. REGISTRAR LA BAJA EN DISCO
    // --------------------------------------

    // Guardamos primero la baja para que pueda recuperarse
    // incluso si el programa se cierra inesperadamente.
    if (!agregarBaja(dniNumerico, bajas)) {

        cerr << "\nNo se pudo registrar la baja del ciudadano.\n";

        return true;
    }

    // --------------------------------------
    // 5. ELIMINAR EL DNI DE CUCKOO HASH
    // --------------------------------------

    // El DNI ya fue registrado como baja.
    // Ahora lo retiramos de la estructura en memoria.
    if (!estructura.eliminar(dniNumerico)) {

        cerr << "\nError: no se pudo eliminar el DNI de Cuckoo Hash.\n";

        // Invalidamos el índice persistente para evitar
        // que se recupere un índice que contiene un ciudadano eliminado.
        error_code error;

        filesystem::remove(RUTA_INDICE, error);

        cerr << "Se debe reconstruir el indice al iniciar nuevamente.\n";

        // Indicamos que ocurrió un problema que requiere
        // detener el uso normal del sistema.
        return false;
    }

    // --------------------------------------
    // 6. ACTUALIZAR EL INDICE PERSISTENTE
    // --------------------------------------

    if (!estructura.guardarIndice(RUTA_INDICE)) {

        cerr << "\nNo se pudo actualizar el indice persistente.\n";

        // Eliminamos el índice anterior para impedir que
        // el programa recupere información desactualizada.
        error_code error;

        filesystem::remove(RUTA_INDICE, error);

        cerr << "El indice sera reconstruido en el siguiente inicio.\n";

        // La baja ya está registrada y la estructura en memoria
        // ya fue actualizada. Por eso no revertimos la eliminación.
    }



    // --------------------------------------
    // 6.5 ACTUALIZAR LOS METADATOS
    // --------------------------------------

    // Registramos el nuevo estado del archivo de bajas.
    bool metadatosGuardados = guardarMetadatosArchivo();

    if (!metadatosGuardados) {

        cerr << "\nADVERTENCIA: la baja fue registrada, "
             << "pero no se pudieron actualizar los metadatos.\n";

        // Invalidamos el índice persistente para evitar
        // recuperar información que no corresponda al estado actual.
        error_code error;

        filesystem::remove(RUTA_INDICE, error);

        cout << "El indice se reconstruira en el siguiente inicio.\n";

    } else {

        cout << "Metadatos actualizados correctamente.\n";
    }


    // --------------------------------------
    // 7. CONFIRMAR LA ELIMINACION
    // --------------------------------------

    cout << "\n========================================\n";
    cout << "CIUDADANO ELIMINADO CORRECTAMENTE\n";
    cout << "========================================\n";

    cout << "DNI eliminado: " << dni << "\n";

    cout << "Ciudadanos activos: "
         << estructura.cantidad() << "\n";

    return true;
}




// ==========================================
// MENU PRINCIPAL
// ==========================================

// Presenta las opciones disponibles del sistema.
void mostrarMenu() {

    cout << "\n========================================\n";
    cout << "SISTEMA DE REGISTRO CIUDADANO\n";
    cout << "========================================\n";

    cout << "1. Buscar ciudadano por DNI\n";
    cout << "2. Mostrar cantidad de ciudadanos\n";
    cout << "3. Registrar nuevo ciudadano\n";
    cout << "4. Eliminar ciudadano por DNI\n";
    cout << "5. Generar DNI aleatorios\n";
    cout << "6. Buscar ciudadano por numero de registro\n";
    cout << "7. Salir\n";

    cout << "\nSeleccione una opcion: ";
}

// ==========================================
// SUBMENU PARA GENERAR DNI ALEATORIOS
// ==========================================

// Presenta las cantidades de DNI que el usuario puede generar.
void mostrarSubmenuDniAleatorios() {

    cout << "\n========================================\n";
    cout << "GENERAR DNI ALEATORIOS\n";
    cout << "========================================\n";

    cout << "1. Generar 10 DNI\n";
    cout << "2. Generar 50 DNI\n";
    cout << "3. Generar 100 DNI\n";
    cout << "4. Cantidad personalizada\n";
    cout << "5. Volver al menu principal\n";

    cout << "\nSeleccione una opcion: ";
}


// ==========================================
// GENERAR DNI ALEATORIOS
// ==========================================

// Controla el submenú y genera muestras de DNI
// utilizando los ciudadanos activos del índice Cuckoo.
void generarDniAleatorios(const CuckooHash& indice) {

    int opcionSubmenu = 0;

    // Mantenemos el submenú activo hasta que el usuario decida volver.
    while (true) {

        mostrarSubmenuDniAleatorios();

        // Validamos que la opción ingresada sea numérica.
        if (!(cin >> opcionSubmenu)) {

            cin.clear();

            cin.ignore(
                numeric_limits<streamsize>::max(),
                '\n'
            );

            cout << "\nIngrese una opcion valida.\n";

            continue;
        }

        // Al seleccionar 5, regresamos al menú principal.
        if (opcionSubmenu == 5) {

            cout << "\nVolviendo al menu principal...\n";

            break;
        }

        // Determinamos cuántos DNI se van a generar.
        size_t cantidad = 0;

        switch (opcionSubmenu) {

            case 1:
                cantidad = 10;
                break;

            case 2:
                cantidad = 50;
                break;

            case 3:
                cantidad = 100;
                break;

            case 4: {

                // Solicitamos una cantidad personalizada.
                unsigned long long cantidadIngresada = 0;

                cout << "\nIngrese la cantidad de DNI que desea generar: ";

                if (!(cin >> cantidadIngresada)) {

                    cin.clear();

                    cin.ignore(
                        numeric_limits<streamsize>::max(),
                        '\n'
                    );

                    cout << "\nIngrese una cantidad numerica valida.\n";

                    continue;
                }

                // Evitamos cantidades iguales a cero.
                if (cantidadIngresada == 0) {

                    cout << "\nLa cantidad debe ser mayor que cero.\n";

                    continue;
                }

                // Verificamos que la cantidad pueda almacenarse en size_t.
                if (cantidadIngresada > numeric_limits<size_t>::max()) {

                    cout << "\nLa cantidad ingresada es demasiado grande.\n";

                    continue;
                }

                cantidad = static_cast<size_t>(cantidadIngresada);

                break;
            }

            default:

                cout << "\nOpcion no valida.\n";

                continue;
        }

        // Comprobamos que existan suficientes ciudadanos activos.
        if (cantidad > indice.cantidad()) {

            cout << "\nNo hay suficientes ciudadanos activos.\n";

            cout << "Ciudadanos disponibles: "
                 << indice.cantidad() << "\n";

            continue;
        }

        // Aquí almacenaremos los DNI aleatorios obtenidos del índice.
        vector<uint32_t> resultado;

        // Solicitamos al índice una muestra sin DNI duplicados.
        if (!indice.obtenerDniAleatorios(cantidad, resultado)) {

            cout << "\nNo fue posible generar la cantidad solicitada.\n";

            continue;
        }

        // Mostramos los DNI generados.
        cout << "\n========================================\n";
        cout << "DNI GENERADOS CORRECTAMENTE\n";
        cout << "========================================\n";

        cout << "Cantidad generada: " << resultado.size() << "\n\n";

        for (uint32_t dni : resultado) {

            // Convertimos el DNI a texto para conservar los ceros iniciales.
            string dniFormateado = to_string(dni);

            // Completamos con ceros hasta alcanzar ocho dígitos.
            if (dniFormateado.size() < 8) {

                dniFormateado =
                    string(8 - dniFormateado.size(), '0')
                    + dniFormateado;
            }

            cout << dniFormateado << '\n';
        }

        cout << "\n========================================\n";
    }
}



    // ==========================================
    // PROGRAMA PRINCIPAL
    // ADMINISTRACION DEL SISTEMA CUCKOO HASH
    // ==========================================

    int main() {

    // Conjunto que almacenará los DNI de los ciudadanos eliminados.
    unordered_set<uint32_t> bajas;

        try {


        // Cargar los DNI de los ciudadanos que fueron eliminados.
        if (!cargarBajas(bajas)) {
            cerr << "Error: no se pudo cargar el archivo de bajas." << endl;
            return 1;
        }

            // --------------------------------------
            // 1. VALIDAR ARCHIVO DE CIUDADANOS
            // --------------------------------------

            // Abrimos el archivo principal en modo binario.
            ifstream archivo(RUTA_ARCHIVO, ios::binary);

            if (!archivo.is_open()) {

                cerr << "No se encontro el archivo de ciudadanos.\n";

                return 1;
            }

            // Leemos la cabecera del archivo.
            char magia[8];

            uint32_t version;
            uint64_t cantidadRegistros;

            // Verificamos que el formato sea compatible.
            if (!archivo.read(magia, 8) ||
                string(magia, 8) != "CIUDAD01" ||
                !leerUint32(archivo, version) ||
                !leerUint64(archivo, cantidadRegistros) ||
                version != 1 ||
                cantidadRegistros >= UINT32_MAX) {

                cerr << "Archivo invalido o incompatible.\n";

                return 1;
            }

            // Cerramos el archivo después de validar la cabecera.
            archivo.close();


        // --------------------------------------
        //  VALIDAR Y CALCULAR CIUDADANOS ACTIVOS
        // --------------------------------------

        // Comprobamos que no existan más bajas que registros físicos.
        if (static_cast<uint64_t>(bajas.size()) > cantidadRegistros) {

            cerr << "Error: existen mas bajas que registros de ciudadanos.\n";

            return 1;
        }

        // Calculamos cuántos ciudadanos continúan activos.
        uint64_t cantidadActivos =
            cantidadRegistros - static_cast<uint64_t>(bajas.size());

        // Mostramos el resumen de los registros.
        cout << "\nTotal de registros fisicos: "
            << cantidadRegistros << "\n";

        cout << "Ciudadanos eliminados: "
            << bajas.size() << "\n";

        cout << "Ciudadanos activos: "
            << cantidadActivos << "\n";




            cout << "\n========================================\n";
            cout << "SISTEMA DE REGISTRO CIUDADANO\n";
            cout << "========================================\n";

        // Mostramos la cantidad real de ciudadanos que siguen activos.
            cout << "Registros disponibles: " << cantidadActivos << endl;

            // --------------------------------------
            // 2. INTENTAR RECUPERAR EL INDICE
            // --------------------------------------

            
cout << "\nVerificando indice persistente...\n";

// Creamos una estructura temporal para intentar recuperar el indice.
CuckooHash indiceTemporal(2);

// Comprobamos si los metadatos corresponden al archivo principal.
bool metadatosValidos = validarMetadatosArchivo();

bool indiceRecuperado = false;

// Solo intentamos recuperar el indice si los metadatos son validos.
if (metadatosValidos) {

    ifstream archivoIndice(RUTA_INDICE, ios::binary);

    // Verificamos si existe el archivo del indice.
    if (archivoIndice.is_open()) {

        archivoIndice.close();

        
// Cargar el indice persistente y comprobar
// que la cantidad de ciudadanos sea correcta.

if (indiceTemporal.cargarIndice(RUTA_INDICE) &&
    indiceTemporal.cantidad() == cantidadActivos) {

    indiceRecuperado = true;

    cout << "\nIndice persistente recuperado correctamente.\n";

    cout << "Ciudadanos activos indexados: "
         << indiceTemporal.cantidad() << "\n";

} else {

    cout << "\nEl indice persistente no pudo recuperarse "
         << "o su cantidad no coincide.\n";

    cout << "Se reconstruira el indice desde el archivo original.\n";
}



    } else {

        cout << "\nNo existe un indice persistente.\n";

    }

} else {

    cout << "\nLos metadatos no existen o no coinciden "
         << "con el archivo principal.\n";

    cout << "Se reconstruira el indice desde el archivo original.\n";

}

            // --------------------------------------
            // 3. CONSTRUIR EL INDICE SI ES NECESARIO
            // --------------------------------------

            // Si no se pudo recuperar el índice, lo construimos.
            if (!indiceRecuperado) {

                cout << "\nSe construira el indice desde el archivo original.\n";

                // Creamos la estructura con la cantidad de registros esperada.
                CuckooHash nuevaEstructura(
                    static_cast<size_t>(cantidadActivos)
                );

                // Construimos el índice utilizando los DNI que no fueron eliminados.
                if (!cargarCiudadanos(nuevaEstructura, bajas)) {

                    cerr << "\nNo se pudo completar la construccion del indice.\n";

                    return 1;
                }

            // Verificamos que la cantidad indexada coincida
            // con la cantidad de ciudadanos activos esperada.
            if (nuevaEstructura.cantidad() != cantidadActivos) {

                cerr << "\nError: la cantidad de ciudadanos indexados "
                    << "no coincide con la cantidad esperada.\n";

                cerr << "Cantidad esperada: " << cantidadActivos << "\n";

                cerr << "Cantidad encontrada: "
                    << nuevaEstructura.cantidad() << "\n";

                return 1;
            }



                // --------------------------------------
                // GUARDAR INDICE PERSISTENTE
                // --------------------------------------

                cout << "\nGuardando indice persistente...\n";

                // Guardamos el índice completo en el archivo binario.
                if (!nuevaEstructura.guardarIndice(RUTA_INDICE)) {

                    cerr << "Error al guardar el indice.\n";

                    return 1;
                }

                cout << "Indice guardado correctamente.\n";

                // Movemos la nueva estructura al índice temporal.
                indiceTemporal = std::move(nuevaEstructura);

                // Guardamos los metadatos del archivo principal.
                if (!guardarMetadatosArchivo()) {

                    cerr << "Error al guardar los metadatos del archivo principal.\n";

                    // Eliminamos el índice para evitar una recuperación incorrecta.
                    error_code error;
                    filesystem::remove(RUTA_INDICE, error);

                    return 1;
                }

                cout << "Metadatos guardados correctamente.\n";
            }


            // --------------------------------------
            // 3.5. VALIDAR INDICE DE POSICIONES
            // --------------------------------------

            // Si Cuckoo Hash se recupero correctamente,
            // comprobamos que el indice auxiliar tambien exista
            // y tenga el tamaño esperado.
            if (indiceRecuperado) {

                if (!validarIndicePosiciones(cantidadRegistros)) {

                    cout << "\nEl indice de posiciones no existe "
                         << "o esta incompleto.\n";

                    // Reconstruimos solamente el indice auxiliar.
                    if (!construirIndicePosiciones()) {

                        cerr << "\nNo se pudo reconstruir "
                             << "el indice de posiciones.\n";

                        return 1;
                    }
                }
                else {

                    cout << "\nIndice de posiciones validado correctamente.\n";
                }
            }


            // --------------------------------------
            // 4. MENU PRINCIPAL
            // --------------------------------------

           int opcion = 0;

        // Controla si el sistema puede continuar funcionando.
        // Si ocurre un error crítico durante una eliminación,
        // se detendrá el menú para evitar inconsistencias.
        bool continuarSistema = true;

do {

    mostrarMenu();

    if (!(cin >> opcion)) {

        cin.clear();

        cin.ignore(
            numeric_limits<streamsize>::max(),
            '\n'
        );

        cout << "Ingrese una opcion valida.\n";

        continue;
    }

    switch (opcion) {

        case 1:

            buscarCiudadano(indiceTemporal);

            break;

        case 2:

            cout << "\nCiudadanos activos: "
                 << indiceTemporal.cantidad()
                 << "\n";

            break;

        case 3:

            registrarCiudadano(
                indiceTemporal,
                cantidadRegistros,
                bajas
            );

            break;

        case 4:

            // Ejecutamos la eliminación del ciudadano.
            // Si devuelve false, ocurrió un error crítico
            // y debemos detener el sistema.
            if (!eliminarCiudadano(indiceTemporal, bajas)) {

                cerr << "\nERROR CRITICO: el sistema "
                     << "debe cerrarse para evitar inconsistencias.\n";

                continuarSistema = false;
            }

            break;

        case 5:

            // Abrimos el submenú para generar DNI aleatorios.
            generarDniAleatorios(indiceTemporal);

            break;

        case 6:

            // Buscamos un ciudadano mediante su numero de registro.
            buscarCiudadanoPorRegistro(
                cantidadRegistros,
                bajas
            );

            break;

        case 7:

            // Cerramos el sistema.
            cout << "\nCerrando el sistema...\n";

            break;

        default:

            cout << "\nOpcion no valida.\n";
    }

} while (opcion != 7 && continuarSistema);

    }

        catch (const exception& error) {

            // Capturamos errores inesperados durante la ejecución.
            cerr << "\nERROR: "
                << error.what() << "\n";

            return 1;
        }

        return 0;
    }