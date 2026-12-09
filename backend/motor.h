
#ifndef MOTOR_H
#define MOTOR_H

#include <string>
#include <vector>
#include <cstdint>
#include <cstddef>
#include <memory>

#include "../Ciudadano.h"

class MotorCiudadanos {

public:

    MotorCiudadanos();
    ~MotorCiudadanos();

    MotorCiudadanos(const MotorCiudadanos&) = delete;
    MotorCiudadanos& operator=(const MotorCiudadanos&) = delete;

    bool inicializar(std::string& error);

    bool buscarPorDNI(
        const std::string& dni,
        Ciudadano& ciudadano,
        double& tiempoMicrosegundos,
        std::string& error
    );

    uint64_t cantidadActivos() const;
    uint64_t cantidadEliminados() const;

    bool registrar(
        const Ciudadano& ciudadano,
        std::string& error
    );

    bool eliminar(
        const std::string& dni,
        std::string& error
    );

    bool buscarPorRegistro(
        uint64_t numeroRegistro,
        Ciudadano& ciudadano,
        std::string& error
    );

    bool generarDniAleatorios(
        size_t cantidad,
        std::vector<std::string>& resultado,
        std::string& error
    );

    bool estaInicializado() const;

private:

    class Implementacion;
    std::unique_ptr<Implementacion> motor;

};

#endif
