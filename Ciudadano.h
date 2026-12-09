//Proteccion contra incluciones multiples
#ifndef CIUDADANO_H
#define CIUDADANO_H

#include <string>

struct Ciudadano {
    std::string dni;
    std::string nombres;
    std::string apellidos;
    std::string nacionalidad;
    std::string lugarNacimiento;

    std::string departamento;
    std::string provincia;
    std::string ciudad;
    std::string distrito;
    std::string ubicacion;

    std::string telefono;
    std::string correo;
    std::string estadoCivil;
};

#endif
