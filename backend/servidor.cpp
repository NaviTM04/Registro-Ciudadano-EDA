
#include "motor.h"
#include "httplib.h"

#include <iostream>
#include <string>
#include <vector>
#include <cstdint>
#include <limits>
#include <sstream>
#include <iomanip>

using namespace std;

// =====================================================
// UTILIDADES JSON
// =====================================================

// Escapa caracteres para construir respuestas JSON.
string escaparJSON(const string& texto) {
    string resultado;

    for (unsigned char c : texto) {
        switch (c) {
            case '"':  resultado += "\\\""; break;
            case '\\': resultado += "\\\\"; break;
            case '\b': resultado += "\\b"; break;
            case '\f': resultado += "\\f"; break;
            case '\n': resultado += "\\n"; break;
            case '\r': resultado += "\\r"; break;
            case '\t': resultado += "\\t"; break;
            default:
                if (c < 0x20) {
                    resultado += '?';
                } else {
                    resultado += static_cast<char>(c);
                }
        }
    }

    return resultado;
}

// Convierte un campo en una propiedad JSON.
string propiedadJSON(
    const string& nombre,
    const string& valor
) {
    return "\"" + nombre + "\":\"" +
           escaparJSON(valor) + "\"";
}

// Recupera una cadena de un objeto JSON.
// Admite los escapes habituales de JSON.
bool obtenerCampoJSON(
    const string& json,
    const string& campo,
    string& valor
) {
    string clave = "\"" + campo + "\"";
    size_t posicion = json.find(clave);

    if (posicion == string::npos) {
        return false;
    }

    posicion = json.find(':', posicion + clave.size());

    if (posicion == string::npos) {
        return false;
    }

    posicion++;

    while (posicion < json.size() &&
           (json[posicion] == ' ' ||
            json[posicion] == '\n' ||
            json[posicion] == '\r' ||
            json[posicion] == '\t')) {
        posicion++;
    }

    if (posicion >= json.size() || json[posicion] != '"') {
        return false;
    }

    posicion++;

    valor.clear();

    while (posicion < json.size()) {
        char c = json[posicion++];

        if (c == '"') {
            return true;
        }

        if (c == '\\') {
            if (posicion >= json.size()) {
                return false;
            }

            char escape = json[posicion++];

            switch (escape) {
                case '"': valor += '"'; break;
                case '\\': valor += '\\'; break;
                case '/': valor += '/'; break;
                case 'b': valor += '\b'; break;
                case 'f': valor += '\f'; break;
                case 'n': valor += '\n'; break;
                case 'r': valor += '\r'; break;
                case 't': valor += '\t'; break;
                default:
                    return false;
            }
        } else {
            valor += c;
        }
    }

    return false;
}

// Serializa los 13 campos del ciudadano.
string ciudadanoJSON(const Ciudadano& c) {
    return "{"
        + propiedadJSON("dni", c.dni) + ","
        + propiedadJSON("nombres", c.nombres) + ","
        + propiedadJSON("apellidos", c.apellidos) + ","
        + propiedadJSON("nacionalidad", c.nacionalidad) + ","
        + propiedadJSON("lugarNacimiento", c.lugarNacimiento) + ","
        + propiedadJSON("departamento", c.departamento) + ","
        + propiedadJSON("provincia", c.provincia) + ","
        + propiedadJSON("ciudad", c.ciudad) + ","
        + propiedadJSON("distrito", c.distrito) + ","
        + propiedadJSON("ubicacion", c.ubicacion) + ","
        + propiedadJSON("telefono", c.telefono) + ","
        + propiedadJSON("correo", c.correo) + ","
        + propiedadJSON("estadoCivil", c.estadoCivil)
        + "}";
}

// Devuelve una respuesta de error JSON.
void responderError(
    httplib::Response& res,
    int estado,
    const string& mensaje
) {
    string json =
        "{\"error\":\"" + escaparJSON(mensaje) + "\"}";

    res.status = estado;
    res.set_content(
        json,
        "application/json; charset=utf-8"
    );
}

// Convierte un parámetro numérico positivo.
bool convertirNumero(
    const string& texto,
    uint64_t& numero
) {
    if (texto.empty()) {
        return false;
    }

    try {
        size_t posicion = 0;
        unsigned long long valor = stoull(texto, &posicion);

        if (posicion != texto.size()) {
            return false;
        }

        numero = static_cast<uint64_t>(valor);
        return true;
    }
    catch (...) {
        return false;
    }
}

// =====================================================
// PROGRAMA PRINCIPAL
// =====================================================

int main() {

    MotorCiudadanos motor;
    string error;

    cout << "========================================\n";
    cout << "     SISTEMA DE REGISTRO CIUDADANO\n";
    cout << "========================================\n";

    cout << "\nInicializando MotorCiudadanos...\n";

    if (!motor.inicializar(error)) {
        cerr << "\nERROR AL INICIALIZAR EL MOTOR:\n";
        cerr << error << "\n";
        return 1;
    }

    cout << "Motor inicializado correctamente.\n";
    cout << "Ciudadanos activos: "
         << motor.cantidadActivos() << "\n";

    httplib::Server servidor;

    // =================================================
    // CORS
    // =================================================

    servidor.set_pre_routing_handler(
        [](const httplib::Request& req,
           httplib::Response& res) {

            res.set_header("Access-Control-Allow-Origin", "http://localhost:5173");

            res.set_header(
                "Access-Control-Allow-Methods",
                "GET, POST, PUT, DELETE, OPTIONS"
            );

            res.set_header(
                "Access-Control-Allow-Headers",
                "Content-Type"
            );

            if (req.method == "OPTIONS") {
                res.status = 204;
                return httplib::Server::HandlerResponse::Handled;
            }

            return httplib::Server::HandlerResponse::Unhandled;
        }
    );

    // =================================================
    // 1. ESTADO DEL MOTOR
    // GET /api/estado
    // =================================================

    
    servidor.Get(
        "/api/estadisticas",
        [&motor](const httplib::Request& req,
                httplib::Response& res) {

            uint64_t activos = motor.cantidadActivos();
            uint64_t eliminados = motor.cantidadEliminados();

            string json =
                "{\"activos\":" + to_string(activos) +
                ",\"eliminados\":" + to_string(eliminados) + "}";

            res.set_content(
                json,
                "application/json; charset=utf-8"
            );
        }
    );


    // =================================================
    // 2. ESTADISTICAS
    // GET /api/estadisticas
    // =================================================

    servidor.Get(
        "/api/estadisticas",
        [&motor](const httplib::Request& req,
                 httplib::Response& res) {

            uint64_t activos = motor.cantidadActivos();

            string json =
                "{\"activos\":" + to_string(activos) + "}";

            res.set_content(
                json,
                "application/json; charset=utf-8"
            );
        }
    );

    // =================================================
    // 3. BUSCAR POR DNI
    // GET /api/buscar?dni=12345678
    // =================================================

    servidor.Get(
        "/api/buscar",
        [&motor](const httplib::Request& req,
                 httplib::Response& res) {

            if (!req.has_param("dni")) {
                responderError(
                    res, 400, "Debe proporcionar un DNI."
                );
                return;
            }

            string dni = req.get_param_value("dni");

            Ciudadano ciudadano;
            double tiempo = 0.0;
            string error;

            if (!motor.buscarPorDNI(
                dni, ciudadano, tiempo, error
            )) {
                responderError(res, 404, error);
                return;
            }

            string json =
                "{\"encontrado\":true,"
                "\"tiempoMicrosegundos\":" +
                to_string(tiempo) +
                ",\"ciudadano\":" +
                ciudadanoJSON(ciudadano) +
                "}";

            res.set_content(
                json,
                "application/json; charset=utf-8"
            );
        }
    );

    // =================================================
    // 4. REGISTRAR CIUDADANO
    // POST /api/registrar
    // =================================================

    servidor.Post(
        "/api/registrar",
        [&motor](const httplib::Request& req,
                 httplib::Response& res) {

            Ciudadano ciudadano;

            bool valido =
                obtenerCampoJSON(req.body, "dni", ciudadano.dni) &&
                obtenerCampoJSON(req.body, "nombres", ciudadano.nombres) &&
                obtenerCampoJSON(req.body, "apellidos", ciudadano.apellidos) &&
                obtenerCampoJSON(req.body, "nacionalidad", ciudadano.nacionalidad) &&
                obtenerCampoJSON(req.body, "lugarNacimiento", ciudadano.lugarNacimiento) &&
                obtenerCampoJSON(req.body, "departamento", ciudadano.departamento) &&
                obtenerCampoJSON(req.body, "provincia", ciudadano.provincia) &&
                obtenerCampoJSON(req.body, "ciudad", ciudadano.ciudad) &&
                obtenerCampoJSON(req.body, "distrito", ciudadano.distrito) &&
                obtenerCampoJSON(req.body, "ubicacion", ciudadano.ubicacion) &&
                obtenerCampoJSON(req.body, "telefono", ciudadano.telefono) &&
                obtenerCampoJSON(req.body, "correo", ciudadano.correo) &&
                obtenerCampoJSON(req.body, "estadoCivil", ciudadano.estadoCivil);

            if (!valido) {
                responderError(
                    res,
                    400,
                    "El JSON debe contener los 13 campos como cadenas."
                );
                return;
            }

            string error;

            if (!motor.registrar(ciudadano, error)) {
                responderError(res, 400, error);
                return;
            }

            string json =
                "{\"registrado\":true,"
                "\"mensaje\":\"Ciudadano registrado correctamente.\","
                "\"activos\":" +
                to_string(motor.cantidadActivos()) +
                "}";

            res.set_content(
                json,
                "application/json; charset=utf-8"
            );
        }
    );

    // =================================================
    // 5. ELIMINAR POR DNI
    // DELETE /api/eliminar?dni=12345678
    // =================================================

    servidor.Delete(
        "/api/eliminar",
        [&motor](const httplib::Request& req,
                 httplib::Response& res) {

            if (!req.has_param("dni")) {
                responderError(
                    res, 400, "Debe proporcionar un DNI."
                );
                return;
            }

            string dni = req.get_param_value("dni");
            string error;

            if (!motor.eliminar(dni, error)) {
                responderError(res, 400, error);
                return;
            }

            string json =
                "{\"eliminado\":true,"
                "\"mensaje\":\"Ciudadano eliminado correctamente.\","
                "\"activos\":" +
                to_string(motor.cantidadActivos()) +
                "}";

            res.set_content(
                json,
                "application/json; charset=utf-8"
            );
        }
    );

    // =================================================
    // 6. BUSCAR POR NUMERO DE REGISTRO
    // GET /api/registro?numero=1
    // =================================================

    servidor.Get(
        "/api/registro",
        [&motor](const httplib::Request& req,
                 httplib::Response& res) {

            if (!req.has_param("numero")) {
                responderError(
                    res, 400,
                    "Debe proporcionar un numero de registro."
                );
                return;
            }

            uint64_t numero = 0;

            if (!convertirNumero(
                req.get_param_value("numero"), numero
            )) {
                responderError(
                    res, 400, "Numero de registro invalido."
                );
                return;
            }

            Ciudadano ciudadano;
            string error;

            if (!motor.buscarPorRegistro(
                numero, ciudadano, error
            )) {
                responderError(res, 404, error);
                return;
            }

            string json =
                "{\"encontrado\":true,"
                "\"numeroRegistro\":" + to_string(numero) +
                ",\"ciudadano\":" +
                ciudadanoJSON(ciudadano) +
                "}";

            res.set_content(
                json,
                "application/json; charset=utf-8"
            );
        }
    );

    // =================================================
    // 7. GENERAR DNI ALEATORIOS
    // GET /api/generar?cantidad=10
    // =================================================

    servidor.Get(
        "/api/generar",
        [&motor](const httplib::Request& req,
                 httplib::Response& res) {

            if (!req.has_param("cantidad")) {
                responderError(
                    res, 400,
                    "Debe indicar la cantidad de DNI."
                );
                return;
            }

            uint64_t cantidad = 0;

            if (!convertirNumero(
                req.get_param_value("cantidad"), cantidad
            )) {
                responderError(
                    res, 400, "Cantidad invalida."
                );
                return;
            }

            if (cantidad > 10000) {
                responderError(
                    res, 400,
                    "La cantidad maxima por solicitud es 10000."
                );
                return;
            }

            vector<string> dnis;
            string error;

            if (!motor.generarDniAleatorios(
                static_cast<size_t>(cantidad),
                dnis,
                error
            )) {
                responderError(res, 400, error);
                return;
            }

            string json = "{\"cantidad\":" +
                          to_string(dnis.size()) +
                          ",\"dnis\":[";

            for (size_t i = 0; i < dnis.size(); i++) {
                if (i > 0) {
                    json += ",";
                }

                json += "\"" + escaparJSON(dnis[i]) + "\"";
            }

            json += "]}";

            res.set_content(
                json,
                "application/json; charset=utf-8"
            );
        }
    );

    // =================================================
    // INICIAR SERVIDOR
    // =================================================

    cout << "\nServidor HTTP iniciado.\n";
    cout << "Direccion: http://localhost:8080\n";
    cout << "\nEndpoints disponibles:\n";
    cout << "GET    /api/estado\n";
    cout << "GET    /api/estadisticas\n";
    cout << "GET    /api/buscar?dni=XXXXXXXX\n";
    cout << "POST   /api/registrar\n";
    cout << "DELETE /api/eliminar?dni=XXXXXXXX\n";
    cout << "GET    /api/registro?numero=1\n";
    cout << "GET    /api/generar?cantidad=10\n";
    cout << "========================================\n";

    if (!servidor.listen("0.0.0.0", 8080)) {
        cerr << "No se pudo iniciar el servidor HTTP.\n";
        return 1;
    }

    return 0;
}
