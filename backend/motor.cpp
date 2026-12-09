
#include "motor.h"

#include "../CuckooHash.h"

#include <iostream>
#include <fstream>
#include <unordered_set>
#include <cstdint>
#include <memory>
#include <mutex>
#include <chrono>
#include <string>
#include <filesystem>
#include <system_error>
#include <limits>
#include <stdexcept>
#include <new>
#include <utility>

using namespace std;


namespace {

    // Rutas de los archivos del sistema.
    const std::string RUTA_ARCHIVO =
        "datos/ciudadanos_33m.dat";

    const std::string RUTA_INDICE =
        "datos/ciudadanos.idx";

    const std::string RUTA_POSICIONES =
        "datos/ciudadanos_posiciones.idx";

    const std::string RUTA_BAJAS =
        "datos/ciudadanos_bajas.dat";

    const std::string RUTA_METADATOS =
        "datos/ciudadanos.meta";

    // Tamaño de la cabecera del archivo principal.
    constexpr uint64_t TAM_CABECERA = 20;



    // ==========================================
    // LECTURA LITTLE-ENDIAN
    // ==========================================

    // Lee un entero de 32 bits.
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

    // Lee un entero de 64 bits.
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

    bool leerCadena(ifstream& archivo, string& texto) {

        uint32_t longitud;

        if (!leerUint32(archivo, longitud)) {
            return false;
        }

        if (longitud > 1024 * 1024) {
            return false;
        }

        texto.resize(longitud);

        if (longitud > 0 &&
            !archivo.read(&texto[0], longitud)) {
            return false;
        }

        return true;
    }

    // ==========================================
    // ESCRITURA LITTLE-ENDIAN
    // ==========================================

    bool escribirUint32(ofstream& archivo, uint32_t valor) {

        unsigned char bytes[4];

        for (int i = 0; i < 4; i++) {
            bytes[i] = static_cast<unsigned char>(
                (valor >> (i * 8)) & 0xFF
            );
        }

        archivo.write(reinterpret_cast<const char*>(bytes), 4);

        return archivo.good();
    }

    bool escribirUint64(ofstream& archivo, uint64_t valor) {

        unsigned char bytes[8];

        for (int i = 0; i < 8; i++) {
            bytes[i] = static_cast<unsigned char>(
                (valor >> (i * 8)) & 0xFF
            );
        }

        archivo.write(reinterpret_cast<const char*>(bytes), 8);

        return archivo.good();
    }







    // ==========================================
    // LECTURA DE UN CIUDADANO COMPLETO
    // ==========================================

    // Recupera los 13 campos de un ciudadano
    // desde el archivo binario.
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
    // CARGAR ARCHIVO DE BAJAS
    // ==========================================

    bool cargarBajas(
        unordered_set<uint32_t>& bajas,
        string& error
    ) {

        // Si el archivo no existe, lo creamos.
        if (!filesystem::exists(RUTA_BAJAS)) {

            ofstream nuevoArchivo(
                RUTA_BAJAS,
                ios::binary | ios::trunc
            );

            if (!nuevoArchivo.is_open()) {
                error = "No se pudo crear el archivo de bajas.";
                return false;
            }

            // Identificador del archivo.
            nuevoArchivo.write("BAJAS001", 8);

            // Versión del formato.
            bool correcto = escribirUint32(nuevoArchivo, 1);

            // Cantidad inicial de DNI eliminados.
            correcto = correcto &&
                escribirUint64(nuevoArchivo, 0);

            nuevoArchivo.flush();
            correcto = correcto && nuevoArchivo.good();

            nuevoArchivo.close();
            correcto = correcto && !nuevoArchivo.fail();

            if (!correcto) {
                error = "Error al inicializar el archivo de bajas.";
                return false;
            }

            return true;
        }

        // Abrimos el archivo existente.
        ifstream archivo(RUTA_BAJAS, ios::binary);

        if (!archivo.is_open()) {
            error = "No se pudo abrir el archivo de bajas.";
            return false;
        }

        // Leemos y validamos el identificador.
        char magia[8];

        if (!archivo.read(magia, 8) ||
            string(magia, 8) != "BAJAS001") {

            error = "Identificador del archivo de bajas invalido.";
            return false;
        }

        uint32_t version;
        uint64_t cantidadDNI;

        // Recuperamos la versión y la cantidad de DNI.
        if (!leerUint32(archivo, version) ||
            !leerUint64(archivo, cantidadDNI)) {

            error = "No se pudo leer la cabecera de bajas.";
            return false;
        }

        // Validamos la versión.
        if (version != 1) {
            error = "Version del archivo de bajas incompatible.";
            return false;
        }

        // Validamos que el tamaño esperado no desborde.
        if (cantidadDNI > (UINT64_MAX - 20) / 4) {
            error = "Cantidad de DNI invalida en el archivo de bajas.";
            return false;
        }

        // Calculamos el tamaño esperado.
        uint64_t tamanoEsperado = 20 + cantidadDNI * 4;

        error_code codigoError;

        uint64_t tamanoReal = filesystem::file_size(
            RUTA_BAJAS,
            codigoError
        );

        if (codigoError || tamanoReal != tamanoEsperado) {
            error = "El archivo de bajas tiene un tamano incorrecto.";
            return false;
        }

        // Utilizamos un conjunto temporal.
        unordered_set<uint32_t> bajasTemporales;

        for (uint64_t i = 0; i < cantidadDNI; i++) {

            uint32_t dni;

            if (!leerUint32(archivo, dni)) {
                error = "Error al leer un DNI del archivo de bajas.";
                return false;
            }

            // Un DNI de ocho dígitos debe ser menor a 100 millones.
            if (dni >= 100000000) {
                error = "Se encontro un DNI numerico invalido.";
                return false;
            }

            // Evitamos DNI duplicados.
            if (!bajasTemporales.insert(dni).second) {
                error = "Se encontro un DNI duplicado en el archivo de bajas.";
                return false;
            }
        }

        // Actualizamos el conjunto original solo si todo fue correcto.
        bajas.swap(bajasTemporales);

        return true;
    }


    // ==========================================
    // VALIDAR ARCHIVO PRINCIPAL DE CIUDADANOS
    // ==========================================

    bool validarArchivoCiudadanos(
        uint64_t& cantidadRegistros,
        string& error
    ) {

        // Abrimos el archivo principal en modo binario.
        ifstream archivo(RUTA_ARCHIVO, ios::binary);

        if (!archivo.is_open()) {
            error = "No se encontro el archivo de ciudadanos.";
            return false;
        }

        // Leemos el identificador del archivo.
        char magia[8];

        uint32_t version;

        // Verificamos la cabecera.
        if (!archivo.read(magia, 8) ||
            string(magia, 8) != "CIUDAD01") {

            error = "Identificador del archivo de ciudadanos invalido.";
            return false;
        }

        // Leemos la versión y la cantidad de registros.
        if (!leerUint32(archivo, version) ||
            !leerUint64(archivo, cantidadRegistros)) {

            error = "No se pudo leer la cabecera del archivo de ciudadanos.";
            return false;
        }

        // Comprobamos que el formato sea compatible.
        if (version != 1) {
            error = "Version del archivo de ciudadanos incompatible.";
            return false;
        }

        // Conservamos la validación del programa original.
        if (cantidadRegistros >= UINT32_MAX) {
            error = "La cantidad de registros supera el limite permitido.";
            return false;
        }

        return true;
    }






    // ==========================================
    // CALCULAR CIUDADANOS ACTIVOS
    // ==========================================

    bool calcularCantidadActivos(
        uint64_t cantidadRegistros,
        const unordered_set<uint32_t>& bajas,
        uint64_t& cantidadActivos,
        string& error
    ) {

        // Comprobamos que no existan más bajas
        // que registros físicos.
        if (static_cast<uint64_t>(bajas.size()) > cantidadRegistros) {

            error = "Existen mas bajas que registros de ciudadanos.";
            return false;
        }

        // Calculamos la cantidad de ciudadanos activos.
        cantidadActivos =
            cantidadRegistros - static_cast<uint64_t>(bajas.size());

        return true;
    }



// ==========================================
// GUARDAR METADATOS
// ==========================================

bool guardarMetadatosArchivo(string& error) {

    error_code codigoError;

    // Obtener tamaño del archivo principal.
    uint64_t tamanoArchivo = filesystem::file_size(
        RUTA_ARCHIVO, codigoError
    );

    if (codigoError) {
        error = "No se pudo obtener el tamaño del archivo principal.";
        return false;
    }

    // Obtener fecha de modificación.
    auto fechaModificacion = filesystem::last_write_time(
        RUTA_ARCHIVO, codigoError
    );

    if (codigoError) {
        error = "No se pudo obtener la fecha del archivo principal.";
        return false;
    }

    int64_t marcaTiempo =
        chrono::duration_cast<chrono::nanoseconds>(
            fechaModificacion.time_since_epoch()
        ).count();

    // Obtener tamaño del archivo de bajas.
    uint64_t tamanoBajas = filesystem::file_size(
        RUTA_BAJAS, codigoError
    );

    if (codigoError) {
        error = "No se pudo obtener el tamaño del archivo de bajas.";
        return false;
    }

    // Obtener fecha del archivo de bajas.
    auto fechaBajas = filesystem::last_write_time(
        RUTA_BAJAS, codigoError
    );

    if (codigoError) {
        error = "No se pudo obtener la fecha del archivo de bajas.";
        return false;
    }

    int64_t marcaTiempoBajas =
        chrono::duration_cast<chrono::nanoseconds>(
            fechaBajas.time_since_epoch()
        ).count();

    // Crear archivo de metadatos.
    ofstream archivo(
        RUTA_METADATOS,
        ios::binary | ios::trunc
    );

    if (!archivo.is_open()) {
        error = "No se pudo crear el archivo de metadatos.";
        return false;
    }

    // Escribir firma y versión del formato.
    archivo.write("CIUMETA1", 8);

    bool correcto = escribirUint32(archivo, 2);

    // Guardar información del archivo principal.
    correcto = correcto &&
        escribirUint64(archivo, tamanoArchivo);

    correcto = correcto &&
        escribirUint64(
            archivo,
            static_cast<uint64_t>(marcaTiempo)
        );

    // Guardar información del archivo de bajas.
    correcto = correcto &&
        escribirUint64(archivo, tamanoBajas);

    correcto = correcto &&
        escribirUint64(
            archivo,
            static_cast<uint64_t>(marcaTiempoBajas)
        );

    // Confirmar escritura y cierre.
    archivo.flush();

    correcto = correcto && archivo.good();

    archivo.close();

    correcto = correcto && !archivo.fail();

    if (!correcto) {
        error = "Error al guardar los metadatos.";
        return false;
    }

    return true;
}


// ==========================================
// VALIDAR METADATOS
// ==========================================

bool validarMetadatosArchivo() {

    // Comprobar que existan los metadatos.
    if (!filesystem::exists(RUTA_METADATOS)) {
        return false;
    }

    error_code codigoError;

    // Obtener información actual del archivo principal.
    uint64_t tamanoActual = filesystem::file_size(
        RUTA_ARCHIVO, codigoError
    );

    if (codigoError) {
        return false;
    }

    auto fechaActual = filesystem::last_write_time(
        RUTA_ARCHIVO, codigoError
    );

    if (codigoError) {
        return false;
    }

    int64_t marcaTiempoActual =
        chrono::duration_cast<chrono::nanoseconds>(
            fechaActual.time_since_epoch()
        ).count();

    // Obtener información actual del archivo de bajas.
    uint64_t tamanoBajasActual = filesystem::file_size(
        RUTA_BAJAS, codigoError
    );

    if (codigoError) {
        return false;
    }

    auto fechaBajasActual = filesystem::last_write_time(
        RUTA_BAJAS, codigoError
    );

    if (codigoError) {
        return false;
    }

    int64_t marcaTiempoBajasActual =
        chrono::duration_cast<chrono::nanoseconds>(
            fechaBajasActual.time_since_epoch()
        ).count();

    // Abrir archivo de metadatos.
    ifstream archivo(RUTA_METADATOS, ios::binary);

    if (!archivo.is_open()) {
        return false;
    }

    // Verificar tamaño exacto: 44 bytes.
    uint64_t tamanoMetadatos = filesystem::file_size(
        RUTA_METADATOS, codigoError
    );

    if (codigoError || tamanoMetadatos != 44) {
        return false;
    }

    // Validar identificador.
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

    // Leer todos los datos almacenados.
    if (!leerUint32(archivo, version) ||
        !leerUint64(archivo, tamanoGuardado) ||
        !leerUint64(archivo, marcaTiempoGuardada) ||
        !leerUint64(archivo, tamanoBajasGuardado) ||
        !leerUint64(archivo, marcaTiempoBajasGuardada)) {

        return false;
    }

    // Verificar versión compatible.
    if (version != 2) {
        return false;
    }

    // Comparar información de ambos archivos.
    if (tamanoActual != tamanoGuardado ||
        static_cast<uint64_t>(marcaTiempoActual) != marcaTiempoGuardada ||
        tamanoBajasActual != tamanoBajasGuardado ||
        static_cast<uint64_t>(marcaTiempoBajasActual) != marcaTiempoBajasGuardada) {

        return false;
    }

    return true;
}



// ==========================================
// VALIDAR INDICE DE POSICIONES
// ==========================================

bool validarIndicePosiciones(uint64_t cantidadRegistros) {

    // Evitar desbordamiento al calcular el tamaño.
    if (cantidadRegistros > UINT64_MAX / sizeof(uint64_t)) {
        return false;
    }

    // Comprobar que el archivo exista.
    if (!filesystem::exists(RUTA_POSICIONES)) {
        return false;
    }

    // Calcular tamaño esperado.
    uint64_t tamanoEsperado =
        cantidadRegistros * sizeof(uint64_t);

    // Obtener tamaño real.
    error_code codigoError;

    uint64_t tamanoReal = filesystem::file_size(
        RUTA_POSICIONES,
        codigoError
    );

    // Comprobar que coincidan.
    if (codigoError || tamanoReal != tamanoEsperado) {
        return false;
    }

    return true;
}





// ==========================================
// CONSTRUIR INDICE DE POSICIONES
// ==========================================

bool construirIndicePosiciones(
    uint64_t cantidadRegistros,
    string& error
) {

    // Abrir el archivo principal.
    ifstream archivo(RUTA_ARCHIVO, ios::binary);

    if (!archivo.is_open()) {
        error = "No se pudo abrir el archivo de ciudadanos.";
        return false;
    }

    // Validar cabecera.
    char magia[8];
    uint32_t version;
    uint64_t cantidadArchivo;

    if (!archivo.read(magia, 8) ||
        string(magia, 8) != "CIUDAD01" ||
        !leerUint32(archivo, version) ||
        !leerUint64(archivo, cantidadArchivo) ||
        version != 1) {

        error = "La cabecera del archivo de ciudadanos es invalida.";
        return false;
    }

    // Comprobar que la cantidad coincida.
    if (cantidadArchivo != cantidadRegistros) {
        error = "La cantidad de registros no coincide.";
        return false;
    }

    // Obtener tamaño físico del archivo.
    error_code codigoError;

    uint64_t tamanoArchivo = filesystem::file_size(
        RUTA_ARCHIVO,
        codigoError
    );

    if (codigoError || tamanoArchivo < TAM_CABECERA) {
        error = "No se pudo obtener el tamaño del archivo principal.";
        return false;
    }

    // Crear el índice desde cero.
    ofstream archivoPosiciones(
        RUTA_POSICIONES,
        ios::binary | ios::trunc
    );

    if (!archivoPosiciones.is_open()) {
        error = "No se pudo crear el indice de posiciones.";
        return false;
    }

    // Recorrer todos los registros físicos.
    for (uint64_t i = 0; i < cantidadRegistros; i++) {

        streampos posicionInicial = archivo.tellg();

        if (posicionInicial == streampos(-1)) {
            error = "No se pudo obtener la posicion del registro.";
            return false;
        }

        uint64_t posicion = static_cast<uint64_t>(
            static_cast<streamoff>(posicionInicial)
        );

        // Guardar posición física.
        if (!escribirUint64(archivoPosiciones, posicion)) {
            error = "Error al guardar una posicion del indice.";
            return false;
        }

        // Leer los 13 campos para avanzar al siguiente registro.
        for (int campo = 0; campo < 13; campo++) {

            string valor;

            if (!leerCadena(archivo, valor)) {
                error = "Error al leer los campos del registro " +
                        to_string(i + 1) + ".";
                return false;
            }
        }
    }

    // Cerrar y verificar escritura.
    archivoPosiciones.close();

    if (archivoPosiciones.fail()) {
        error = "Error al cerrar el indice de posiciones.";
        return false;
    }

    // Validar el tamaño final.
    if (!validarIndicePosiciones(cantidadRegistros)) {
        error = "El indice de posiciones generado esta incompleto.";
        return false;
    }

    return true;
}

    
// ==========================================
// LEER POSICION DE UN REGISTRO
// ==========================================

bool leerPosicionRegistro(
    uint64_t numeroRegistro,
    uint64_t& posicion,
    string& error
) {

    if (numeroRegistro == 0) {
        error = "El numero de registro debe ser mayor que cero.";
        return false;
    }

    ifstream archivo(RUTA_POSICIONES, ios::binary);

    if (!archivo.is_open()) {
        error = "No se pudo abrir el indice de posiciones.";
        return false;
    }

    // Cada posición ocupa 8 bytes.
    uint64_t desplazamiento = (numeroRegistro - 1) * 8;

    if (desplazamiento >
        static_cast<uint64_t>(numeric_limits<streamoff>::max())) {

        error = "El numero de registro supera el limite permitido.";
        return false;
    }

    archivo.seekg(
        static_cast<streamoff>(desplazamiento),
        ios::beg
    );

    if (!archivo) {
        error = "No se pudo acceder a la posicion solicitada.";
        return false;
    }

    if (!leerUint64(archivo, posicion)) {
        error = "No se pudo leer la posicion del registro.";
        return false;
    }

    return true;
}



// ==========================================
// ESCRITURA DE CADENAS Y CIUDADANOS
// ==========================================

bool escribirCadenaMotor(ofstream& archivo, const string& texto) {

    // El formato almacena la longitud en un entero de 32 bits.
    if (texto.size() > 1024 * 1024 ||
        texto.size() > UINT32_MAX) {
        return false;
    }

    uint32_t longitud = static_cast<uint32_t>(texto.size());

    if (!escribirUint32(archivo, longitud)) {
        return false;
    }

    if (longitud > 0) {
        archivo.write(texto.data(), longitud);
    }

    return archivo.good();
}


bool escribirCiudadanoMotor(
    ofstream& archivo,
    const Ciudadano& ciudadano
) {

    // Mantener exactamente el orden de los 13 campos
    // utilizado por el archivo binario original.
    return
        escribirCadenaMotor(archivo, ciudadano.dni) &&
        escribirCadenaMotor(archivo, ciudadano.nombres) &&
        escribirCadenaMotor(archivo, ciudadano.apellidos) &&
        escribirCadenaMotor(archivo, ciudadano.nacionalidad) &&
        escribirCadenaMotor(archivo, ciudadano.lugarNacimiento) &&
        escribirCadenaMotor(archivo, ciudadano.departamento) &&
        escribirCadenaMotor(archivo, ciudadano.provincia) &&
        escribirCadenaMotor(archivo, ciudadano.ciudad) &&
        escribirCadenaMotor(archivo, ciudadano.distrito) &&
        escribirCadenaMotor(archivo, ciudadano.ubicacion) &&
        escribirCadenaMotor(archivo, ciudadano.telefono) &&
        escribirCadenaMotor(archivo, ciudadano.correo) &&
        escribirCadenaMotor(archivo, ciudadano.estadoCivil);
}


// ==========================================
// ACTUALIZAR CANTIDAD EN LA CABECERA
// ==========================================

bool actualizarCantidadRegistrosMotor(uint64_t cantidad) {

    // Abrimos el archivo para lectura y escritura sin truncarlo.
    fstream archivo(
        RUTA_ARCHIVO,
        ios::binary | ios::in | ios::out
    );

    if (!archivo.is_open()) {
        return false;
    }

    // La cantidad está almacenada después de:
    // 8 bytes de firma + 4 bytes de versión.
    archivo.seekp(12, ios::beg);

    if (!archivo) {
        return false;
    }

    unsigned char bytes[8];

    // Escribir el entero en formato little-endian.
    for (int i = 0; i < 8; i++) {
        bytes[i] = static_cast<unsigned char>(
            (cantidad >> (i * 8)) & 0xFF
        );
    }

    archivo.write(reinterpret_cast<const char*>(bytes), 8);
    archivo.flush();

    bool correcto = archivo.good();

    archivo.close();

    return correcto && !archivo.fail();
}



bool actualizarCantidadBajasMotor(uint64_t cantidad) {

    fstream archivo(
        RUTA_BAJAS,
        ios::binary | ios::in | ios::out
    );

    if (!archivo.is_open()) {
        return false;
    }

    // La cantidad está almacenada después de:
    // 8 bytes de firma + 4 bytes de versión.
    archivo.seekp(12, ios::beg);

    if (!archivo) {
        return false;
    }

    unsigned char bytes[8];

    for (int i = 0; i < 8; i++) {
        bytes[i] = static_cast<unsigned char>(
            (cantidad >> (i * 8)) & 0xFF
        );
    }

    archivo.write(
        reinterpret_cast<const char*>(bytes),
        8
    );

    archivo.flush();

    bool correcto = archivo.good();

    archivo.close();

    return correcto && !archivo.fail();
}










}






// Implementación interna del motor.
class MotorCiudadanos::Implementacion {

public:

    // Aquí mantendremos las estructuras y el estado
    // que actualmente administra main.cpp.

    CuckooHash indice{2};

    unordered_set<uint32_t> bajas;

    uint64_t cantidadRegistros = 0;

    bool inicializado = false;

    mutex mutexMotor;
};


// Constructor.
MotorCiudadanos::MotorCiudadanos()
    : motor(std::make_unique<Implementacion>()) {
}

// Destructor.
MotorCiudadanos::~MotorCiudadanos() = default;




// ==========================================
// INICIALIZAR MOTOR DE CIUDADANOS
// ==========================================

bool MotorCiudadanos::inicializar(string& error) {

    // Evitar inicializaciones simultáneas.
    lock_guard<mutex> bloqueo(motor->mutexMotor);

    // Si el motor ya está inicializado, no repetir el proceso.
    if (motor->inicializado) {
        return true;
    }

    // ======================================
    // 1. CARGAR ARCHIVO DE BAJAS
    // ======================================

    unordered_set<uint32_t> bajasTemporales;

    if (!cargarBajas(bajasTemporales, error)) {
        return false;
    }

    // ======================================
    // 2. VALIDAR ARCHIVO PRINCIPAL
    // ======================================

    uint64_t cantidadRegistros = 0;

    if (!validarArchivoCiudadanos(cantidadRegistros, error)) {
        return false;
    }

    // ======================================
    // 3. CALCULAR CANTIDAD DE ACTIVOS
    // ======================================

    uint64_t activosEsperados = 0;

    if (!calcularCantidadActivos(
        cantidadRegistros,
        bajasTemporales,
        activosEsperados,
        error
    )) {
        return false;
    }

    // ======================================
    // 4. VALIDAR METADATOS
    // ======================================

    if (!validarMetadatosArchivo()) {

        error =
            "Los metadatos no son validos. "
            "No se puede recuperar el indice persistente.";

        return false;
    }

    // ======================================
    // 5. RECUPERAR CUCKOO HASH
    // ======================================

    if (!motor->indice.cargarIndice(RUTA_INDICE)) {

        error =
            "No se pudo recuperar el indice Cuckoo Hash.";

        return false;
    }

    // Comprobar que la cantidad recuperada coincida.
    if (motor->indice.cantidad() != activosEsperados) {

        error =
            "La cantidad de elementos del indice "
            "no coincide con los ciudadanos activos.";

        return false;
    }

    // ======================================
    // 6. VALIDAR INDICE DE POSICIONES
    // ======================================

    if (!validarIndicePosiciones(cantidadRegistros)) {

        error =
            "El indice de posiciones no existe "
            "o tiene un tamaño incorrecto.";

        return false;
    }

    // ======================================
    // 7. FINALIZAR INICIALIZACION
    // ======================================

    motor->bajas.swap(bajasTemporales);

    motor->cantidadRegistros = cantidadRegistros;

    motor->inicializado = true;

    return true;
}





bool MotorCiudadanos::buscarPorDNI(
    const string& dni,
    Ciudadano& ciudadano,
    double& tiempoMicrosegundos,
    string& error
) {
    // Evitar operaciones simultáneas sobre el motor.
    lock_guard<mutex> bloqueo(motor->mutexMotor);

    tiempoMicrosegundos = 0.0;
    error.clear();

    // 1. Comprobar que el motor esté inicializado.
    if (!motor->inicializado) {
        error = "El motor de ciudadanos no esta inicializado.";
        return false;
    }

    // 2. Validar que el DNI tenga exactamente 8 digitos.
    if (dni.size() != 8) {
        error = "El DNI debe contener exactamente 8 digitos.";
        return false;
    }

    for (char caracter : dni) {
        if (caracter < '0' || caracter > '9') {
            error = "El DNI solo debe contener numeros.";
            return false;
        }
    }

    // 3. Convertir el DNI a numero para consultar Cuckoo Hash.
    uint32_t dniNumerico = 0;

    for (char caracter : dni) {
        dniNumerico = dniNumerico * 10 + (caracter - '0');
    }

    // 4. Buscar el DNI y medir el tiempo de Cuckoo Hash.
    uint64_t posicionArchivo = 0;

    auto inicio = chrono::steady_clock::now();

    bool encontrado = motor->indice.buscar(
        dniNumerico,
        posicionArchivo
    );

    auto fin = chrono::steady_clock::now();

    tiempoMicrosegundos =
        chrono::duration<double, micro>(fin - inicio).count();

    if (!encontrado) {
        error = "No existe un ciudadano con ese DNI.";
        return false;
    }

    // 5. Abrir el archivo principal.
    ifstream archivo(RUTA_ARCHIVO, ios::binary);

    if (!archivo.is_open()) {
        error = "No se pudo abrir el archivo de ciudadanos.";
        return false;
    }

    // 6. Ir directamente a la posicion encontrada.
    if (posicionArchivo >
        static_cast<uint64_t>(numeric_limits<streamoff>::max())) {
        error = "La posicion del ciudadano es invalida.";
        return false;
    }

    archivo.seekg(
        static_cast<streamoff>(posicionArchivo),
        ios::beg
    );

    if (!archivo) {
        error = "No se pudo acceder a la posicion del ciudadano.";
        return false;
    }

    // 7. Recuperar los 13 campos del ciudadano.
    Ciudadano ciudadanoTemporal;

    if (!leerCiudadano(archivo, ciudadanoTemporal)) {
        error = "No se pudieron recuperar los datos del ciudadano.";
        return false;
    }

    // 8. Comprobar que el registro corresponda al DNI solicitado.
    if (ciudadanoTemporal.dni != dni) {
        error = "El DNI recuperado no coincide con el solicitado.";
        return false;
    }

    // 9. Entregar los datos recuperados.
    ciudadano = std::move(ciudadanoTemporal);

    return true;
}


// ==========================================
// BUSCAR CIUDADANO POR NUMERO DE REGISTRO
// ==========================================

bool MotorCiudadanos::buscarPorRegistro(
    uint64_t numeroRegistro,
    Ciudadano& ciudadano,
    string& error
) {

    // Evitar operaciones simultaneas sobre el motor.
    lock_guard<mutex> bloqueo(motor->mutexMotor);

    error.clear();

    // 1. Comprobar que el motor este inicializado.
    if (!motor->inicializado) {
        error = "El motor de ciudadanos no esta inicializado.";
        return false;
    }

    // 2. Validar el numero de registro.
    if (numeroRegistro == 0 ||
        numeroRegistro > motor->cantidadRegistros) {

        error = "El numero de registro esta fuera del rango permitido.";
        return false;
    }

    // 3. Obtener la posicion fisica desde el indice de posiciones.
    uint64_t posicionArchivo = 0;

    if (!leerPosicionRegistro(
        numeroRegistro,
        posicionArchivo,
        error
    )) {
        return false;
    }

    // 4. Validar que la posicion pueda utilizarse con seekg.
    if (posicionArchivo >
        static_cast<uint64_t>(numeric_limits<streamoff>::max())) {

        error = "La posicion del registro es invalida.";
        return false;
    }

    // 5. Abrir el archivo principal.
    ifstream archivo(RUTA_ARCHIVO, ios::binary);

    if (!archivo.is_open()) {
        error = "No se pudo abrir el archivo de ciudadanos.";
        return false;
    }

    // 6. Acceder directamente a la posicion fisica.
    archivo.seekg(
        static_cast<streamoff>(posicionArchivo),
        ios::beg
    );

    if (!archivo) {
        error = "No se pudo acceder al registro solicitado.";
        return false;
    }

    // 7. Recuperar los 13 campos del ciudadano.
    Ciudadano ciudadanoTemporal;

    if (!leerCiudadano(archivo, ciudadanoTemporal)) {
        error = "No se pudieron recuperar los datos del ciudadano.";
        return false;
    }

    // 8. Validar el formato del DNI recuperado.
    if (ciudadanoTemporal.dni.size() != 8) {
        error = "El DNI almacenado en el registro es invalido.";
        return false;
    }

    uint32_t dniNumerico = 0;

    for (char caracter : ciudadanoTemporal.dni) {

        if (caracter < '0' || caracter > '9') {
            error = "El DNI almacenado contiene caracteres invalidos.";
            return false;
        }

        dniNumerico =
            dniNumerico * 10 + (caracter - '0');
    }

    // 9. Comprobar si el ciudadano fue eliminado.
    if (motor->bajas.find(dniNumerico) != motor->bajas.end()) {

        error = "El registro corresponde a un ciudadano eliminado.";
        return false;
    }

    // 10. Verificar que el ciudadano exista en Cuckoo Hash.
    uint64_t posicionIndice = 0;

    bool encontrado = motor->indice.buscar(
        dniNumerico,
        posicionIndice
    );

    if (!encontrado) {
        error = "El ciudadano no existe en el indice Cuckoo Hash.";
        return false;
    }

    // 11. Comprobar que ambas posiciones coincidan.
    if (posicionIndice != posicionArchivo) {
        error = "La posicion del registro no coincide con el indice Cuckoo Hash.";
        return false;
    }

    // 12. Entregar los datos recuperados.
    ciudadano = std::move(ciudadanoTemporal);

    return true;
}




// ==========================================
// GENERAR DNI ALEATORIOS
// ==========================================

bool MotorCiudadanos::generarDniAleatorios(
    size_t cantidad,
    vector<string>& resultado,
    string& error
) {

    // Evitar operaciones simultaneas sobre el motor.
    lock_guard<mutex> bloqueo(motor->mutexMotor);

    error.clear();
    resultado.clear();

    // 1. Comprobar que el motor este inicializado.
    if (!motor->inicializado) {
        error = "El motor de ciudadanos no esta inicializado.";
        return false;
    }

    // 2. Validar la cantidad solicitada.
    if (cantidad > motor->indice.cantidad()) {
        error = "La cantidad solicitada supera los ciudadanos activos.";
        return false;
    }

    // 3. Obtener DNI aleatorios mediante Cuckoo Hash.
    vector<uint32_t> dniNumericos;

    if (!motor->indice.obtenerDniAleatorios(
        cantidad,
        dniNumericos
    )) {

        error = "No se pudieron generar los DNI aleatorios.";
        return false;
    }

    // 4. Reservar espacio para los resultados.
    resultado.reserve(dniNumericos.size());

    // 5. Convertir los DNI numericos a cadenas de 8 digitos.
    for (uint32_t dni : dniNumericos) {

        string dniTexto(8, '0');

        for (int i = 7; i >= 0; i--) {

            dniTexto[i] = '0' + (dni % 10);

            dni /= 10;
        }

        resultado.push_back(std::move(dniTexto));
    }

    return true;
}





// ==========================================
// REGISTRAR NUEVO CIUDADANO
// ==========================================

bool MotorCiudadanos::registrar(
    const Ciudadano& ciudadano,
    string& error
) {

    // Evitar operaciones simultaneas sobre el motor.
    lock_guard<mutex> bloqueo(motor->mutexMotor);

    error.clear();

    // ======================================
    // 1. VALIDAR INICIALIZACION
    // ======================================

    if (!motor->inicializado) {
        error = "El motor de ciudadanos no esta inicializado.";
        return false;
    }

    // ======================================
    // 2. VALIDAR DNI
    // ======================================

    if (ciudadano.dni.size() != 8) {
        error = "El DNI debe contener exactamente 8 digitos.";
        return false;
    }

    uint32_t dniNumerico = 0;

    for (char caracter : ciudadano.dni) {

        if (caracter < '0' || caracter > '9') {
            error = "El DNI solo debe contener numeros.";
            return false;
        }

        dniNumerico =
            dniNumerico * 10 + (caracter - '0');
    }

    // ======================================
    // 3. VALIDAR LONGITUD DE LOS CAMPOS
    // ======================================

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

        if (campo->size() > 1024 * 1024) {
            error = "Uno de los campos supera el limite de 1 MB.";
            return false;
        }
    }

    // ======================================
    // 4. COMPROBAR SI EL DNI FUE ELIMINADO
    // ======================================

    if (motor->bajas.find(dniNumerico) != motor->bajas.end()) {
        error = "El DNI pertenece a un ciudadano eliminado.";
        return false;
    }

    // ======================================
    // 5. COMPROBAR SI EL DNI YA EXISTE
    // ======================================

    uint64_t posicionExistente = 0;

    if (motor->indice.buscar(dniNumerico, posicionExistente)) {
        error = "Ya existe un ciudadano registrado con ese DNI.";
        return false;
    }

    // ======================================
    // 6. VALIDAR LIMITE DE REGISTROS
    // ======================================

    if (motor->cantidadRegistros >= UINT32_MAX - 1) {
        error = "Se alcanzo el limite maximo de registros.";
        return false;
    }

    uint64_t cantidadAnterior = motor->cantidadRegistros;
    uint64_t cantidadNueva = cantidadAnterior + 1;

    // ======================================
    // 7. OBTENER POSICION DE INSERCION
    // ======================================

    error_code codigoError;

    uint64_t posicionInicial = filesystem::file_size(
        RUTA_ARCHIVO,
        codigoError
    );

    if (codigoError || posicionInicial < TAM_CABECERA) {
        error = "No se pudo obtener la posicion del archivo principal.";
        return false;
    }

    if (posicionInicial >
        static_cast<uint64_t>(numeric_limits<streamoff>::max())) {

        error = "La posicion del archivo supera el limite permitido.";
        return false;
    }

    // El indice de posiciones debe estar consistente
    // antes de agregar una nueva entrada.
    if (!validarIndicePosiciones(cantidadAnterior)) {
        error = "El indice de posiciones no es valido. No se puede registrar.";
        return false;
    }

    uint64_t tamanoPosicionesAnterior = filesystem::file_size(
        RUTA_POSICIONES,
        codigoError
    );

    if (codigoError) {
        error = "No se pudo obtener el tamaño del indice de posiciones.";
        return false;
    }

    // ======================================
    // 8. VARIABLES PARA CONTROLAR LA OPERACION
    // ======================================

    bool archivoPrincipalModificado = false;
    bool indiceCuckooModificado = false;
    bool indicePosicionesModificado = false;
    bool cabeceraModificada = false;

    // Controla que la reversión no se ejecute dos veces.
    bool reversaEjecutada = false;

    // ======================================
    // 9. FUNCION DE REVERSA
    // ======================================
    auto revertirOperacion = [&]() {


        reversaEjecutada = true;


        bool correcto = true;

        // Retirar el ciudadano del indice Cuckoo.
        if (indiceCuckooModificado) {

            if (!motor->indice.eliminar(dniNumerico)) {
                correcto = false;
            }

            // Restaurar el indice persistente anterior.
            if (!motor->indice.guardarIndice(RUTA_INDICE)) {
                correcto = false;
            }
        }

        // Restaurar la cantidad anterior en la cabecera.
        if (cabeceraModificada) {

            if (!actualizarCantidadRegistrosMotor(cantidadAnterior)) {
                correcto = false;
            }
        }

        // Restaurar el tamaño anterior del indice de posiciones.
        if (indicePosicionesModificado) {

            error_code errorResize;

            filesystem::resize_file(
                RUTA_POSICIONES,
                tamanoPosicionesAnterior,
                errorResize
            );

            if (errorResize) {
                correcto = false;
            }
        }

        // Restaurar el tamaño anterior del archivo principal.
        if (archivoPrincipalModificado) {

            error_code errorResize;

            filesystem::resize_file(
                RUTA_ARCHIVO,
                posicionInicial,
                errorResize
            );

            if (errorResize) {
                correcto = false;
            }
        }

        // Actualizar los metadatos con los archivos restaurados.
        string errorMetadatos;

        if (!guardarMetadatosArchivo(errorMetadatos)) {
            correcto = false;
        }

        if (!correcto) {
            throw runtime_error(
                "Error critico: no se pudo completar la reversa "
                "del registro. Se requiere revisar los archivos."
            );
        }
    };

    // ======================================
    // 10. AGREGAR CIUDADANO AL ARCHIVO PRINCIPAL
    // ======================================

    try {

        ofstream archivo(
            RUTA_ARCHIVO,
            ios::binary | ios::app
        );

        if (!archivo.is_open()) {
            error = "No se pudo abrir el archivo para registrar al ciudadano.";
            return false;
        }

        archivoPrincipalModificado = true;

        bool correcto = escribirCiudadanoMotor(archivo, ciudadano);

        archivo.flush();
        correcto = correcto && archivo.good();

        archivo.close();
        correcto = correcto && !archivo.fail();

        if (!correcto) {
            error = "No se pudieron guardar los datos del ciudadano.";
            revertirOperacion();
            return false;
        }

        // ======================================
        // 11. INSERTAR EN CUCKOO HASH
        // ======================================

        bool insertado = motor->indice.insertar(
            dniNumerico,
            posicionInicial
        );

        if (!insertado) {
            error = "No se pudo insertar el ciudadano en Cuckoo Hash.";
            revertirOperacion();
            return false;
        }

        indiceCuckooModificado = true;

        // ======================================
        // 12. ACTUALIZAR INDICE DE POSICIONES
        // ======================================

        ofstream archivoPosiciones(
            RUTA_POSICIONES,
            ios::binary | ios::app
        );

        if (!archivoPosiciones.is_open()) {
            error = "No se pudo abrir el indice de posiciones.";
            revertirOperacion();
            return false;
        }

        // Marcar el archivo como modificado antes de intentar escribir.
        indicePosicionesModificado = true;



        bool posicionGuardada = escribirUint64(
            archivoPosiciones,
            posicionInicial
        );

        archivoPosiciones.flush();
        posicionGuardada =
            posicionGuardada && archivoPosiciones.good();

        archivoPosiciones.close();
        posicionGuardada =
            posicionGuardada && !archivoPosiciones.fail();

        if (!posicionGuardada) {
            error = "No se pudo actualizar el indice de posiciones.";
            revertirOperacion();
            return false;
        }

        

        // ======================================
        // 13. ACTUALIZAR CABECERA DEL ARCHIVO
        // ======================================

        cabeceraModificada = true;

        if (!actualizarCantidadRegistrosMotor(cantidadNueva)) {
            error = "No se pudo actualizar la cantidad de registros.";
            revertirOperacion();
            return false;
        }

        // ======================================
        // 14. GUARDAR INDICE CUCKOO PERSISTENTE
        // ======================================

        if (!motor->indice.guardarIndice(RUTA_INDICE)) {
            error = "No se pudo guardar el indice Cuckoo Hash.";
            revertirOperacion();
            return false;
        }

        // ======================================
        // 15. ACTUALIZAR METADATOS
        // ======================================

        if (!guardarMetadatosArchivo(error)) {
            revertirOperacion();
            return false;
        }

        // ======================================
        // 16. ACTUALIZAR ESTADO DEL MOTOR
        // ======================================

        motor->cantidadRegistros = cantidadNueva;

        return true;
    }
    catch (const exception& excepcion) {

        // Si la operacion produjo una excepcion,
        // intentamos restaurar el estado anterior.
    if (!reversaEjecutada &&
        (archivoPrincipalModificado ||
        indiceCuckooModificado ||
        indicePosicionesModificado ||
        cabeceraModificada)) {

        revertirOperacion();
    }

        error = string("Error al registrar ciudadano: ") +
                excepcion.what();

        return false;
    }
}




// ==========================================
// ELIMINAR CIUDADANO
// ==========================================

bool MotorCiudadanos::eliminar(
    const string& dni,
    string& error
) {

    // Evitar operaciones simultaneas sobre el motor.
    lock_guard<mutex> bloqueo(motor->mutexMotor);

    error.clear();

    // ======================================
    // 1. VALIDAR INICIALIZACION
    // ======================================

    if (!motor->inicializado) {
        error = "El motor de ciudadanos no esta inicializado.";
        return false;
    }

    // ======================================
    // 2. VALIDAR DNI
    // ======================================

    if (dni.size() != 8) {
        error = "El DNI debe contener exactamente 8 digitos.";
        return false;
    }

    uint32_t dniNumerico = 0;

    for (char caracter : dni) {

        if (caracter < '0' || caracter > '9') {
            error = "El DNI solo debe contener numeros.";
            return false;
        }

        dniNumerico =
            dniNumerico * 10 + (caracter - '0');
    }

    // ======================================
    // 3. COMPROBAR SI YA FUE ELIMINADO
    // ======================================

    if (motor->bajas.find(dniNumerico) != motor->bajas.end()) {
        error = "El ciudadano ya se encuentra eliminado.";
        return false;
    }

    // ======================================
    // 4. BUSCAR EL DNI EN CUCKOO HASH
    // ======================================

    uint64_t posicionCiudadano = 0;

    if (!motor->indice.buscar(dniNumerico, posicionCiudadano)) {
        error = "No existe un ciudadano activo con ese DNI.";
        return false;
    }

    // ======================================
    // 5. VALIDAR ARCHIVO DE BAJAS
    // ======================================

    uint64_t cantidadBajasAnterior =
        static_cast<uint64_t>(motor->bajas.size());

    if (cantidadBajasAnterior >
        (UINT64_MAX - 20) / 4) {

        error = "Se alcanzo el limite del archivo de bajas.";
        return false;
    }

    uint64_t tamanoEsperado =
        20 + cantidadBajasAnterior * 4;

    error_code codigoError;

    uint64_t tamanoBajasAnterior =
        filesystem::file_size(
            RUTA_BAJAS,
            codigoError
        );

    if (codigoError ||
        tamanoBajasAnterior != tamanoEsperado) {

        error = "El archivo de bajas tiene un tamano incorrecto.";
        return false;
    }

    // ======================================
    // 6. CONTROLAR LAS MODIFICACIONES
    // ======================================

    bool indiceCuckooModificado = false;
    bool archivoBajasModificado = false;
    bool bajaEnMemoria = false;

    bool reversaEjecutada = false;

    // ======================================
    // 7. FUNCION DE REVERSA
    // ======================================

    auto revertirOperacion = [&]() {

        if (reversaEjecutada) {
            return true;
        }

        reversaEjecutada = true;

        bool correcto = true;

        // Restaurar el indice Cuckoo.
        if (indiceCuckooModificado) {

            try {

                bool restaurado = motor->indice.insertar(
                    dniNumerico,
                    posicionCiudadano
                );

                if (!restaurado) {
                    correcto = false;
                }

                if (!motor->indice.guardarIndice(RUTA_INDICE)) {
                    correcto = false;
                }

            }
            catch (...) {
                correcto = false;
            }
        }

        // Restaurar el archivo de bajas.
        if (archivoBajasModificado) {

            error_code errorResize;

            filesystem::resize_file(
                RUTA_BAJAS,
                tamanoBajasAnterior,
                errorResize
            );

            if (errorResize) {
                correcto = false;
            }

            if (!actualizarCantidadBajasMotor(
                cantidadBajasAnterior
            )) {
                correcto = false;
            }
        }

        // Restaurar el conjunto de bajas en memoria.
        if (bajaEnMemoria) {
            motor->bajas.erase(dniNumerico);
        }

        // Restaurar los metadatos.
        if (indiceCuckooModificado ||
            archivoBajasModificado) {

            string errorMetadatos;

            if (!guardarMetadatosArchivo(errorMetadatos)) {
                correcto = false;
            }
        }

        return correcto;
    };

    // ======================================
    // 8. EJECUTAR ELIMINACION
    // ======================================

    try {

        // Eliminar el DNI del indice en memoria.
        if (!motor->indice.eliminar(dniNumerico)) {

            error = "No se pudo eliminar el DNI del indice Cuckoo Hash.";
            return false;
        }

        indiceCuckooModificado = true;

        // ======================================
        // 9. AGREGAR DNI AL ARCHIVO DE BAJAS
        // ======================================

        ofstream archivoBajas(
            RUTA_BAJAS,
            ios::binary | ios::app
        );

        if (!archivoBajas.is_open()) {

            error = "No se pudo abrir el archivo de bajas.";

            if (!revertirOperacion()) {
                error += " Error critico al restaurar el indice.";
            }

            return false;
        }

        // Marcar antes de escribir para contemplar
        // una escritura parcial.
        archivoBajasModificado = true;

        bool correcto = escribirUint32(
            archivoBajas,
            dniNumerico
        );

        archivoBajas.flush();

        correcto = correcto && archivoBajas.good();

        archivoBajas.close();

        correcto = correcto && !archivoBajas.fail();

        if (!correcto) {

            error = "No se pudo guardar el DNI en el archivo de bajas.";

            if (!revertirOperacion()) {
                error += " Error critico durante la reversa.";
            }

            return false;
        }

        // ======================================
        // 10. ACTUALIZAR CANTIDAD DE BAJAS
        // ======================================

        uint64_t cantidadBajasNueva =
            cantidadBajasAnterior + 1;

        if (!actualizarCantidadBajasMotor(
            cantidadBajasNueva
        )) {

            error = "No se pudo actualizar la cantidad de bajas.";

            if (!revertirOperacion()) {
                error += " Error critico durante la reversa.";
            }

            return false;
        }

        // ======================================
        // 11. GUARDAR INDICE CUCKOO
        // ======================================

        if (!motor->indice.guardarIndice(RUTA_INDICE)) {

            error = "No se pudo guardar el indice Cuckoo Hash.";

            if (!revertirOperacion()) {
                error += " Error critico durante la reversa.";
            }

            return false;
        }

        // ======================================
        // 12. ACTUALIZAR METADATOS
        // ======================================

        if (!guardarMetadatosArchivo(error)) {

            if (!revertirOperacion()) {
                error += " Error critico durante la reversa.";
            }

            return false;
        }

        // ======================================
        // 13. ACTUALIZAR BAJAS EN MEMORIA
        // ======================================

        auto resultadoInsercion =
            motor->bajas.insert(dniNumerico);

        if (!resultadoInsercion.second) {

            error = "El DNI ya estaba registrado en el conjunto de bajas.";

            if (!revertirOperacion()) {
                error += " Error critico durante la reversa.";
            }

            return false;
        }

        bajaEnMemoria = true;

        return true;
    }
    catch (const exception& excepcion) {

        if (!reversaEjecutada &&
            (indiceCuckooModificado ||
             archivoBajasModificado)) {

            if (!revertirOperacion()) {
                error =
                    "Error critico: no se pudo restaurar "
                    "completamente el estado anterior.";
                return false;
            }
        }

        error = string("Error al eliminar ciudadano: ") +
                excepcion.what();

        return false;
    }
    catch (...) {

        if (!reversaEjecutada &&
            (indiceCuckooModificado ||
             archivoBajasModificado)) {

            if (!revertirOperacion()) {
                error =
                    "Error critico: no se pudo restaurar "
                    "completamente el estado anterior.";
                return false;
            }
        }

        error = "Ocurrio un error desconocido al eliminar el ciudadano.";

        return false;
    }
}







// ==========================================
// OBTENER CANTIDAD DE CIUDADANOS ACTIVOS
// ==========================================

uint64_t MotorCiudadanos::cantidadActivos() const {

    lock_guard<mutex> bloqueo(motor->mutexMotor);

    if (!motor->inicializado) {
        return 0;
    }

    return motor->indice.cantidad();
}



// ==========================================
// OBTENER CANTIDAD DE CIUDADANOS ELIMINADOS
// ==========================================

uint64_t MotorCiudadanos::cantidadEliminados() const {

    lock_guard<mutex> bloqueo(motor->mutexMotor);

    if (!motor->inicializado) {
        return 0;
    }

    return static_cast<uint64_t>(motor->bajas.size());
}










// ==========================================
// COMPROBAR ESTADO DEL MOTOR
// ==========================================

bool MotorCiudadanos::estaInicializado() const {

    lock_guard<mutex> bloqueo(motor->mutexMotor);

    return motor->inicializado;
}

