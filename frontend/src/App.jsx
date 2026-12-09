
import { useState, useEffect } from "react";
import {
  Users,
  Home,
  Search,
  ChartNoAxesColumnIncreasing,
  UserPlus,
  Trash2,
  Dices,
  Hash,
  Power,
  Database,
  FileText,
} from "lucide-react";

import "./App.css";

const API_URL = "http://localhost:8080";

const opciones = [
  { id: "inicio", nombre: "Inicio", icono: Home },
  { id: "buscar", nombre: "Buscar por DNI", icono: Search },
  {
    id: "cantidad",
    nombre: "Cantidad de ciudadanos",
    icono: ChartNoAxesColumnIncreasing,
  },
  { id: "registrar", nombre: "Registrar ciudadano", icono: UserPlus },
  { id: "eliminar", nombre: "Eliminar por DNI", icono: Trash2 },
  { id: "generar", nombre: "Generar DNI aleatorios", icono: Dices },
  { id: "registro", nombre: "Buscar por N° de registro", icono: Hash },
];

function App() {
  const [pagina, setPagina] = useState("inicio");
  const [dni, setDni] = useState("");
  const [mensaje, setMensaje] = useState("");

  const [ciudadano, setCiudadano] = useState(null);
  const [cargandoBusqueda, setCargandoBusqueda] = useState(false);
  const [tiempoBusqueda, setTiempoBusqueda] = useState(null);


// Estados para registrar ciudadanos
const camposIniciales = {
  dni: "",
  nombres: "",
  apellidos: "",
  nacionalidad: "",
  lugarNacimiento: "",
  departamento: "",
  provincia: "",
  ciudad: "",
  distrito: "",
  ubicacion: "",
  telefono: "",
  correo: "",
  estadoCivil: "",
};

  const [nuevoCiudadano, setNuevoCiudadano] = useState(camposIniciales);
  const [mensajeRegistro, setMensajeRegistro] = useState("");
  const [tipoMensajeRegistro, setTipoMensajeRegistro] = useState("");
  const [cargandoRegistro, setCargandoRegistro] = useState(false);




  // Estados para eliminar ciudadanos
const [dniEliminar, setDniEliminar] = useState("");
const [ciudadanoEliminar, setCiudadanoEliminar] = useState(null);
const [mensajeEliminar, setMensajeEliminar] = useState("");
const [tipoMensajeEliminar, setTipoMensajeEliminar] = useState("");
const [cargandoBusquedaEliminar, setCargandoBusquedaEliminar] = useState(false);
const [cargandoEliminar, setCargandoEliminar] = useState(false);




// Estados para generar DNI aleatorios
const [cantidadGenerar, setCantidadGenerar] = useState("10");
const [dnisGenerados, setDnisGenerados] = useState([]);
const [mensajeGeneracion, setMensajeGeneracion] = useState("");
const [tipoMensajeGeneracion, setTipoMensajeGeneracion] = useState("");
const [cargandoGeneracion, setCargandoGeneracion] = useState(false);



// Estados para buscar por número de registro
const [numeroRegistro, setNumeroRegistro] = useState("");
const [ciudadanoRegistro, setCiudadanoRegistro] = useState(null);
const [mensajeRegistroBusqueda, setMensajeRegistroBusqueda] = useState("");
const [tipoMensajeRegistroBusqueda, setTipoMensajeRegistroBusqueda] = useState("");
const [cargandoRegistroBusqueda, setCargandoRegistroBusqueda] = useState(false);










  // Estados de las estadísticas
  const [estadisticas, setEstadisticas] = useState({
    activos: null,
    eliminados: null,
  });

  const [cargandoEstadisticas, setCargandoEstadisticas] = useState(true);
  const [errorEstadisticas, setErrorEstadisticas] = useState("");

  

  // Obtener estadísticas desde el servidor C++
  useEffect(() => {
    const obtenerEstadisticas = async () => {
      try {
        setCargandoEstadisticas(true);
        setErrorEstadisticas("");

        const respuesta = await fetch(`${API_URL}/api/estadisticas`);

        if (!respuesta.ok) {
          throw new Error("El servidor respondió con un error.");
        }

        const datos = await respuesta.json();

        if (typeof datos.activos !== "number") {
          throw new Error("La respuesta del servidor no contiene la cantidad de activos.");
        }

        setEstadisticas({
        activos: datos.activos,
        eliminados: datos.eliminados,
      });
      } catch (error) {
        console.error("Error al obtener estadísticas:", error);
        setErrorEstadisticas(
          "No se pudo conectar con el servidor C++."
        );
      } finally {
        setCargandoEstadisticas(false);
      }
    };

    obtenerEstadisticas();
  }, []);

  const paginaActual = opciones.find(
    (opcion) => opcion.id === pagina
  );

  // Búsqueda por DNI (pendiente de conectar con su endpoint)
  const buscarPorDNI = async (e) => {



  e.preventDefault();

  if (!/^\d{8}$/.test(dni)) {
    setMensaje("Ingresa un DNI válido de 8 dígitos.");
    setCiudadano(null);
    return;
  }

  setCargandoBusqueda(true);
  setMensaje("");
  setCiudadano(null);
  setTiempoBusqueda(null);

  try {
    const respuesta = await fetch(
      `${API_URL}/api/buscar?dni=${encodeURIComponent(dni)}`
    );

    const datos = await respuesta.json();

    if (!respuesta.ok) {
      setMensaje(datos.error || "No se encontró el ciudadano.");
      return;
    }

    setCiudadano(datos.ciudadano);
    setTiempoBusqueda(datos.tiempoMicrosegundos);

  } catch (error) {
      setMensaje(
        "No se pudo conectar con el servidor C++. Verifica que esté ejecutándose."
      );
    } finally {
      setCargandoBusqueda(false);
    }
  };




const manejarCambioRegistro = (e) => {
  const { name, value } = e.target;

  setNuevoCiudadano((anterior) => ({
    ...anterior,
    [name]: name === "dni" || name === "telefono"
      ? value.replace(/\D/g, "")
      : value,
  }));

  setMensajeRegistro("");
};

const registrarCiudadano = async (e) => {
  e.preventDefault();

  if (!/^\d{8}$/.test(nuevoCiudadano.dni)) {
    setMensajeRegistro("El DNI debe contener exactamente 8 dígitos.");
    setTipoMensajeRegistro("error");
    return;
  }

  if (!nuevoCiudadano.nombres.trim() ||
      !nuevoCiudadano.apellidos.trim()) {
    setMensajeRegistro("Los nombres y apellidos son obligatorios.");
    setTipoMensajeRegistro("error");
    return;
  }

  setCargandoRegistro(true);
  setMensajeRegistro("");

  try {
    const respuesta = await fetch(`${API_URL}/api/registrar`, {
      method: "POST",
      headers: {
        "Content-Type": "application/json",
      },
      body: JSON.stringify(nuevoCiudadano),
    });

    const datos = await respuesta.json();

    if (!respuesta.ok) {
      throw new Error(datos.error || "No se pudo registrar el ciudadano.");
    }

    setMensajeRegistro(
      datos.mensaje || "Ciudadano registrado correctamente."
    );
    setTipoMensajeRegistro("exito");

    setNuevoCiudadano(camposIniciales);

    // Actualizar estadísticas con el valor devuelto por C++.
    if (typeof datos.activos === "number") {
      setEstadisticas((anterior) => ({
        ...anterior,
        activos: datos.activos,
      }));
    } else {
      // Si el backend no devuelve la cantidad, volver a consultarla.
      const actualizacion = await fetch(`${API_URL}/api/estadisticas`);
      if (actualizacion.ok) {
        const estadisticasActualizadas = await actualizacion.json();
        setEstadisticas((anterior) => ({
          ...anterior,
          activos: estadisticasActualizadas.activos,
        }));
      }
    }

  } catch (error) {
    setMensajeRegistro(error.message || "Error de conexión con el servidor.");
    setTipoMensajeRegistro("error");
  } finally {
    setCargandoRegistro(false);
  }
};




  // Buscar ciudadano antes de eliminarlo
const buscarCiudadanoEliminar = async (e) => {
  e.preventDefault();

  if (!/^\d{8}$/.test(dniEliminar)) {
    setMensajeEliminar("Ingresa un DNI válido de 8 dígitos.");
    setTipoMensajeEliminar("error");
    setCiudadanoEliminar(null);
    return;
  }

  setCargandoBusquedaEliminar(true);
  setMensajeEliminar("");
  setCiudadanoEliminar(null);

  try {
    const respuesta = await fetch(
      `${API_URL}/api/buscar?dni=${encodeURIComponent(dniEliminar)}`
    );

    const datos = await respuesta.json();

    if (!respuesta.ok) {
      throw new Error(datos.error || "No se encontró el ciudadano.");
    }

    setCiudadanoEliminar(datos.ciudadano);
    setMensajeEliminar("Ciudadano encontrado. Verifica sus datos antes de eliminarlo.");
    setTipoMensajeEliminar("exito");

  } catch (error) {
    setMensajeEliminar(error.message);
    setTipoMensajeEliminar("error");
  } finally {
    setCargandoBusquedaEliminar(false);
  }
};

// Eliminar ciudadano
const eliminarCiudadano = async () => {
  if (!ciudadanoEliminar) return;

  const confirmar = window.confirm(
    `¿Estás seguro de eliminar al ciudadano ${ciudadanoEliminar.nombres} ${ciudadanoEliminar.apellidos}, DNI ${ciudadanoEliminar.dni}?`
  );

  if (!confirmar) return;

  setCargandoEliminar(true);
  setMensajeEliminar("");

  try {
    const respuesta = await fetch(
      `${API_URL}/api/eliminar?dni=${encodeURIComponent(ciudadanoEliminar.dni)}`,
      { method: "DELETE" }
    );

    const datos = await respuesta.json();

    if (!respuesta.ok) {
      throw new Error(datos.error || "No se pudo eliminar el ciudadano.");
    }

    setMensajeEliminar(datos.mensaje || "Ciudadano eliminado correctamente.");
    setTipoMensajeEliminar("exito");
    setCiudadanoEliminar(null);
    setDniEliminar("");

    // Actualizar cantidad de ciudadanos activos
    if (typeof datos.activos === "number") {
      setEstadisticas((anterior) => ({
        ...anterior,
        activos: datos.activos,
      }));
    } else {
      const actualizacion = await fetch(`${API_URL}/api/estadisticas`);
      if (actualizacion.ok) {
        const datosActualizados = await actualizacion.json();

        setEstadisticas((anterior) => ({
          ...anterior,
          activos: datosActualizados.activos,
        }));
      }
    }

  } catch (error) {
    setMensajeEliminar(error.message || "Error al eliminar el ciudadano.");
    setTipoMensajeEliminar("error");
  } finally {
    setCargandoEliminar(false);
  }
};




// Generar DNI aleatorios
const generarDnis = async (e) => {
  e.preventDefault();

  const cantidad = Number(cantidadGenerar);

  if (!Number.isInteger(cantidad) || cantidad < 1 || cantidad > 1000) {
    setMensajeGeneracion("Ingresa una cantidad entre 1 y 1000.");
    setTipoMensajeGeneracion("error");
    return;
  }

  setCargandoGeneracion(true);
  setMensajeGeneracion("");
  setDnisGenerados([]);

  try {
    const respuesta = await fetch(
      `${API_URL}/api/generar?cantidad=${cantidad}`
    );

    const datos = await respuesta.json();

    if (!respuesta.ok) {
      throw new Error(datos.error || "No se pudieron generar los DNI.");
    }

    if (!Array.isArray(datos.dnis)) {
      throw new Error("La respuesta del servidor no contiene una lista de DNI.");
    }

    setDnisGenerados(datos.dnis);
    setMensajeGeneracion(
      `Se generaron ${datos.dnis.length} DNI correctamente.`
    );
    setTipoMensajeGeneracion("exito");

  } catch (error) {
    setMensajeGeneracion(
      error.message || "No se pudo conectar con el servidor C++."
    );
    setTipoMensajeGeneracion("error");
  } finally {
    setCargandoGeneracion(false);
  }
};


// Buscar ciudadano por número de registro
const buscarPorNumeroRegistro = async (e) => {
  e.preventDefault();

  const numero = Number(numeroRegistro);

  if (!Number.isInteger(numero) || numero < 1) {
    setMensajeRegistroBusqueda("Ingresa un número de registro válido.");
    setTipoMensajeRegistroBusqueda("error");
    setCiudadanoRegistro(null);
    return;
  }

  setCargandoRegistroBusqueda(true);
  setMensajeRegistroBusqueda("");
  setCiudadanoRegistro(null);

  try {
    const respuesta = await fetch(
      `${API_URL}/api/registro?numero=${encodeURIComponent(numero)}`
    );

    const datos = await respuesta.json();

    if (!respuesta.ok) {
      throw new Error(datos.error || "No se encontró el registro.");
    }

    if (!datos.ciudadano) {
      throw new Error("El servidor no devolvió los datos del ciudadano.");
    }

    setCiudadanoRegistro(datos.ciudadano);
    setMensajeRegistroBusqueda(
      `Registro N.° ${datos.numeroRegistro ?? numero} encontrado correctamente.`
    );
    setTipoMensajeRegistroBusqueda("exito");

  } catch (error) {
    setMensajeRegistroBusqueda(
      error.message || "No se pudo conectar con el servidor C++."
    );
    setTipoMensajeRegistroBusqueda("error");
  } finally {
    setCargandoRegistroBusqueda(false);
  }
};









  return (
    <div className="app-container">
      <aside className="sidebar">
        <div className="brand">
          <div className="brand-icon">
            <Users size={32} />
          </div>

          <div>
            <h2>
              Registro<br />
              Ciudadano
            </h2>
            <span>Proyecto Final EDA</span>
          </div>
        </div>

        <nav className="sidebar-menu">
          {opciones.map((opcion) => {
            const Icono = opcion.icono;

            return (
              <button
                key={opcion.id}
                className={`menu-item ${
                  pagina === opcion.id ? "active" : ""
                }`}
                onClick={() => setPagina(opcion.id)}
              >
                <Icono size={20} />
                <span>{opcion.nombre}</span>
              </button>
            );
          })}

          <button
            className="menu-item exit-item"
            onClick={() => setPagina("salir")}
          >
            <Power size={20} />
            <span>Salir del sistema</span>
          </button>
        </nav>

        <div className="sidebar-footer">
          <span>Sistema de Registro Ciudadano</span>
          <small>Gestión de datos · EDA</small>
        </div>
      </aside>

      <main className="main-content">
        {pagina === "inicio" ? (
          <>
            <header className="page-header">
              <div className="header-title">
                <div className="title-line"></div>

                <div>
                  <span>Sistema de</span>
                  <h1>
                    Registro <strong>Ciudadano</strong>
                  </h1>
                  <p>Gestión de 33 millones de ciudadanos</p>
                </div>
              </div>

              <div className="database-badge">
                <Database size={30} />

                <div>
                  <strong>Estructuras de Datos</strong>
                  <span>Cuckoo Hash + Índice Posicional</span>
                </div>
              </div>
            </header>

            <section className="statistics">
              <article className="stat-card stat-primary">
                <div className="stat-icon">
                  <Users size={35} />
                </div>

                <div>
                  <span>Ciudadanos registrados</span>
                  <h2>33,000,000</h2>
                </div>
              </article>

              <article className="stat-card">
                <div className="stat-icon">
                  <FileText size={35} />
                </div>

                <div>
                  <span>Registros activos</span>
                  <h2>
                    {cargandoEstadisticas
                      ? "Cargando..."
                      : estadisticas.activos !== null
                        ? estadisticas.activos.toLocaleString("en-US")
                        : "--"}
                  </h2>
                </div>
              </article>

              <article className="stat-card">
                <div className="stat-icon">
                  <Trash2 size={35} />
                </div>

                <div>
                  <span>Registros eliminados</span>
                  <h2>
                    {estadisticas.eliminados !== null
                      ? estadisticas.eliminados.toLocaleString("en-US")
                      : "--"}
                  </h2>
                </div>
              </article>
            </section>

            {errorEstadisticas && (
              <p className="search-message">
                {errorEstadisticas}
              </p>
            )}

            <section className="welcome-section">
              <h2>Bienvenido al sistema</h2>
              <p>
                Selecciona una opción del menú lateral para comenzar
                a gestionar los registros ciudadanos.
              </p>
            </section>
          </>


        ) : pagina === "cantidad" ? (
          <section className="statistics-page">
            <header className="section-header">
              <div className="section-icon">
                <ChartNoAxesColumnIncreasing size={36} />
              </div>

              <div>
                <h1>Cantidad de ciudadanos</h1>
                <p>
                  Consulta la cantidad actual de ciudadanos activos en el sistema.
                </p>
              </div>
            </header>

            <div className="statistics-detail-card">
              <div className="stat-icon">
                <Users size={42} />
              </div>

              <span>Ciudadanos activos</span>

              <h2>
                {cargandoEstadisticas
                  ? "Cargando..."
                  : estadisticas.activos !== null
                    ? estadisticas.activos.toLocaleString("en-US")
                    : "--"}
              </h2>

              <p>
                Total de registros actualmente activos en la base de datos.
              </p>

              {errorEstadisticas && (
                <div className="register-message error">
                  {errorEstadisticas}
                </div>
              )}

              <button
                type="button"
                className="statistics-refresh-button"
                onClick={async () => {
                  setCargandoEstadisticas(true);
                  setErrorEstadisticas("");

                  try {
                    const respuesta = await fetch(
                      `${API_URL}/api/estadisticas`
                    );

                    if (!respuesta.ok) {
                      throw new Error("No se pudieron actualizar las estadísticas.");
                    }

                    const datos = await respuesta.json();

                    if (typeof datos.activos !== "number") {
                      throw new Error("La respuesta no contiene la cantidad de activos.");
                    }

                    setEstadisticas({ activos: datos.activos });
                  } catch (error) {
                    setErrorEstadisticas(error.message);
                  } finally {
                    setCargandoEstadisticas(false);
                  }
                }}
                disabled={cargandoEstadisticas}
              >
                <ChartNoAxesColumnIncreasing size={18} />
                {cargandoEstadisticas ? "Actualizando..." : "Actualizar cantidad"}
              </button>
            </div>
          </section>


        ) : pagina === "buscar" ? (
          <section className="search-page">
            <header className="section-header">
              <div className="section-icon">
                <Search size={36} />
              </div>

              <div>
                <h1>Buscar por DNI</h1>
                <p>
                  Consulta los datos de un ciudadano utilizando su DNI.
                </p>
              </div>
            </header>

            <form className="search-card" onSubmit={buscarPorDNI}>
              <label htmlFor="dni">DNI del ciudadano</label>

              <div className="search-controls">
                <input
                  id="dni"
                  type="text"
                  inputMode="numeric"
                  maxLength={8}
                  placeholder="Ingresa el DNI (8 dígitos)..."
                  value={dni}
                  onChange={(e) => {
                    setDni(e.target.value.replace(/\D/g, ""));
                    setMensaje("");
                  }}
                />

                <button type="submit">
                  <Search size={19} />
                  Buscar
                </button>
              </div>

              {mensaje && (
                <p className="search-message">{mensaje}</p>
              )}
            </form>

            
{cargandoBusqueda ? (
  <div className="search-result-empty">
    <Users size={42} />
    <h2>Buscando ciudadano...</h2>
    <p>Consultando el índice Cuckoo Hash.</p>
  </div>
) : ciudadano ? (
  <div className="search-result-empty">
    <div className="section-icon">
      <Users size={42} />
    </div>

    <h2>Ciudadano encontrado</h2>

    <p>
      Información recuperada correctamente desde el motor C++.
    </p>

    <div className="citizen-details">
      {[
        ["DNI", ciudadano.dni],
        ["Nombres", ciudadano.nombres],
        ["Apellidos", ciudadano.apellidos],
        ["Nacionalidad", ciudadano.nacionalidad],
        ["Lugar de nacimiento", ciudadano.lugarNacimiento],
        ["Departamento", ciudadano.departamento],
        ["Provincia", ciudadano.provincia],
        ["Ciudad", ciudadano.ciudad],
        ["Distrito", ciudadano.distrito],
        ["Ubicación", ciudadano.ubicacion],
        ["Teléfono", ciudadano.telefono],
        ["Correo", ciudadano.correo],
        ["Estado civil", ciudadano.estadoCivil],
      ].map(([etiqueta, valor]) => (
        <div className="citizen-field" key={etiqueta}>
          <span>{etiqueta}</span>
          <strong>{valor || "No especificado"}</strong>
        </div>
      ))}
    </div>

    {tiempoBusqueda !== null && (
      <p className="search-time">
        Tiempo de búsqueda: {tiempoBusqueda} microsegundos
      </p>
    )}
  </div>
) : (
  <div className="search-result-empty">
    <Users size={42} />
    <h2>Consulta de ciudadano</h2>
    <p>
      Ingresa un DNI para consultar la información del ciudadano.
    </p>
  </div>
)}

          
          </section>

        ) : pagina === "registrar" ? (
          <section className="register-page">
            <header className="section-header">
              <div className="section-icon">
                <UserPlus size={36} />
              </div>

              <div>
                <h1>Registrar ciudadano</h1>
                <p>
                  Completa los datos para incorporar un nuevo ciudadano al sistema.
                </p>
              </div>
            </header>

            <form className="register-card" onSubmit={registrarCiudadano}>
              <div className="register-grid">
                {[
                  ["dni", "DNI", "12345678"],
                  ["nombres", "Nombres", "Nombres del ciudadano"],
                  ["apellidos", "Apellidos", "Apellidos del ciudadano"],
                  ["nacionalidad", "Nacionalidad", "Ej. Peruana"],
                  ["lugarNacimiento", "Lugar de nacimiento", "Lugar de nacimiento"],
                  ["departamento", "Departamento", "Ej. Lima"],
                  ["provincia", "Provincia", "Ej. Lima"],
                  ["ciudad", "Ciudad", "Ej. Lima"],
                  ["distrito", "Distrito", "Ej. Miraflores"],
                  ["ubicacion", "Ubicación", "Dirección o ubicación"],
                  ["telefono", "Teléfono", "Número de teléfono"],
                  ["correo", "Correo electrónico", "correo@ejemplo.com"],
                  ["estadoCivil", "Estado civil", "Ej. Soltero"],
                ].map(([nombre, etiqueta, placeholder]) => (
                  <div className="register-field" key={nombre}>
                    <label htmlFor={`registro-${nombre}`}>
                      {etiqueta}
                      {["dni", "nombres", "apellidos"].includes(nombre) && (
                        <span className="required-mark"> *</span>
                      )}
                    </label>

                    <input
                      id={`registro-${nombre}`}
                      name={nombre}
                      type="text"
                      placeholder={placeholder}
                      value={nuevoCiudadano[nombre]}
                      onChange={manejarCambioRegistro}
                      maxLength={nombre === "dni" ? 8 : 150}
                      required={["dni", "nombres", "apellidos"].includes(nombre)}
                      inputMode={
                        nombre === "dni" || nombre === "telefono"
                          ? "numeric"
                          : "text"
                      }
                    />
                  </div>
                ))}
              </div>

              {mensajeRegistro && (
                <div className={`register-message ${tipoMensajeRegistro}`}>
                  {mensajeRegistro}
                </div>
              )}

              <div className="register-actions">
                <button
                  type="button"
                  className="register-clear"
                  onClick={() => {
                    setNuevoCiudadano(camposIniciales);
                    setMensajeRegistro("");
                    setTipoMensajeRegistro("");
                  }}
                  disabled={cargandoRegistro}
                >
                  Limpiar formulario
                </button>

                <button
                  type="submit"
                  className="register-submit"
                  disabled={cargandoRegistro}
                >
                  <UserPlus size={19} />
                  {cargandoRegistro ? "Registrando..." : "Registrar ciudadano"}
                </button>
              </div>

              <p className="register-note">
                Los campos marcados con * son obligatorios.
              </p>
            </form>
          </section>



        ) : pagina === "eliminar" ? (
          <section className="search-page">
            <header className="section-header">
              <div className="section-icon">
                <Trash2 size={36} />
              </div>

              <div>
                <h1>Eliminar por DNI</h1>
                <p>
                  Busca un ciudadano y verifica sus datos antes de eliminarlo del sistema.
                </p>
              </div>
            </header>

            <form
              className="search-card"
              onSubmit={buscarCiudadanoEliminar}
            >
              <label htmlFor="dni-eliminar">
                DNI del ciudadano
              </label>

              <div className="search-controls">
                <input
                  id="dni-eliminar"
                  type="text"
                  inputMode="numeric"
                  maxLength={8}
                  placeholder="Ingresa el DNI (8 dígitos)..."
                  value={dniEliminar}
                  onChange={(e) => {
                    setDniEliminar(e.target.value.replace(/\D/g, ""));
                    setMensajeEliminar("");
                    setCiudadanoEliminar(null);
                  }}
                />

                <button
                  type="submit"
                  disabled={cargandoBusquedaEliminar || cargandoEliminar}
                >
                  <Search size={19} />
                  {cargandoBusquedaEliminar ? "Buscando..." : "Buscar"}
                </button>
              </div>
            </form>

            {mensajeEliminar && (
              <div className={`register-message ${tipoMensajeEliminar}`}>
                {mensajeEliminar}
              </div>
            )}

            {ciudadanoEliminar && (
              <div className="search-result-empty delete-result">
                <div className="section-icon">
                  <Users size={42} />
                </div>

                <h2>Ciudadano encontrado</h2>

                <p>
                  Verifica que los datos correspondan al ciudadano que deseas eliminar.
                </p>

                <div className="citizen-details">
                  {[
                    ["DNI", ciudadanoEliminar.dni],
                    ["Nombres", ciudadanoEliminar.nombres],
                    ["Apellidos", ciudadanoEliminar.apellidos],
                    ["Nacionalidad", ciudadanoEliminar.nacionalidad],
                    ["Lugar de nacimiento", ciudadanoEliminar.lugarNacimiento],
                    ["Departamento", ciudadanoEliminar.departamento],
                    ["Provincia", ciudadanoEliminar.provincia],
                    ["Ciudad", ciudadanoEliminar.ciudad],
                    ["Distrito", ciudadanoEliminar.distrito],
                    ["Ubicación", ciudadanoEliminar.ubicacion],
                    ["Teléfono", ciudadanoEliminar.telefono],
                    ["Correo", ciudadanoEliminar.correo],
                    ["Estado civil", ciudadanoEliminar.estadoCivil],
                  ].map(([etiqueta, valor]) => (
                    <div className="citizen-field" key={etiqueta}>
                      <span>{etiqueta}</span>
                      <strong>{valor || "No especificado"}</strong>
                    </div>
                  ))}
                </div>

                <div className="register-actions">
                  <button
                    type="button"
                    className="register-submit delete-submit"
                    onClick={eliminarCiudadano}
                    disabled={cargandoEliminar}
                  >
                    <Trash2 size={19} />
                    {cargandoEliminar ? "Eliminando..." : "Eliminar ciudadano"}
                  </button>
                </div>
              </div>
            )}
          </section>

          

        ) : pagina === "generar" ? (
          <section className="generate-page">
            <header className="section-header">
              <div className="section-icon">
                <Dices size={36} />
              </div>

              <div>
                <h1>Generar DNI aleatorios</h1>
                <p>
                  Genera una lista de DNI aleatorios utilizando el motor C++.
                </p>
              </div>
            </header>

            <form className="generate-card" onSubmit={generarDnis}>
              <div className="generate-form-content">
                <div className="generate-field">
                  <label htmlFor="cantidad-generar">
                    Cantidad de DNI
                  </label>

                  <input
                    id="cantidad-generar"
                    type="number"
                    min="1"
                    max="1000"
                    value={cantidadGenerar}
                    onChange={(e) => setCantidadGenerar(e.target.value)}
                    placeholder="Ej. 10"
                    disabled={cargandoGeneracion}
                  />

                  <small>
                    Puedes generar entre 1 y 1000 DNI por operación.
                  </small>
                </div>

                <button
                  type="submit"
                  className="generate-button"
                  disabled={cargandoGeneracion}
                >
                  <Dices size={19} />
                  {cargandoGeneracion
                    ? "Generando..."
                    : "Generar DNI"}
                </button>
              </div>
            </form>

            {mensajeGeneracion && (
              <div className={`register-message ${tipoMensajeGeneracion}`}>
                {mensajeGeneracion}
              </div>
            )}

            {dnisGenerados.length > 0 && (
              <div className="generated-results">
                <div className="generated-header">
                  <div>
                    <h2>DNI generados</h2>
                    <p>
                      Se obtuvieron {dnisGenerados.length} resultados.
                    </p>
                  </div>

                  <button
                    type="button"
                    className="copy-dnis-button"
                    onClick={async () => {
                      try {
                        await navigator.clipboard.writeText(
                          dnisGenerados.join("\n")
                        );
                        alert("DNI copiados al portapapeles.");
                      } catch {
                        alert("No se pudieron copiar los DNI.");
                      }
                    }}
                  >
                    <FileText size={18} />
                    Copiar todos
                  </button>
                </div>

                <div className="generated-grid">
                  {dnisGenerados.map((dniGenerado, index) => (
                    <div className="generated-item" key={`${dniGenerado}-${index}`}>
                      <span>{String(index + 1).padStart(2, "0")}</span>
                      <strong>{dniGenerado}</strong>
                    </div>
                  ))}
                </div>
              </div>
            )}
          </section>


) : pagina === "registro" ? (
  <section className="search-page">
    <header className="section-header">
      <div className="section-icon">
        <Hash size={36} />
      </div>

      <div>
        <h1>Buscar por número de registro</h1>
        <p>
          Consulta la información de un ciudadano utilizando su posición de registro.
        </p>
      </div>
    </header>

    <form
      className="search-card"
      onSubmit={buscarPorNumeroRegistro}
    >
      <label htmlFor="numero-registro">
        Número de registro
      </label>

      <div className="search-controls">
        <input
          id="numero-registro"
          type="number"
          min="1"
          placeholder="Ingresa el número de registro..."
          value={numeroRegistro}
          onChange={(e) => {
            setNumeroRegistro(e.target.value);
            setMensajeRegistroBusqueda("");
            setCiudadanoRegistro(null);
          }}
        />

        <button
          type="submit"
          disabled={cargandoRegistroBusqueda}
        >
          <Search size={19} />
          {cargandoRegistroBusqueda ? "Buscando..." : "Buscar"}
        </button>
      </div>
    </form>

    {mensajeRegistroBusqueda && (
      <div className={`register-message ${tipoMensajeRegistroBusqueda}`}>
        {mensajeRegistroBusqueda}
      </div>
    )}

    {cargandoRegistroBusqueda ? (
      <div className="search-result-empty">
        <Users size={42} />
        <h2>Buscando registro...</h2>
        <p>Consultando el índice posicional.</p>
      </div>
    ) : ciudadanoRegistro ? (
      <div className="search-result-empty">
        <div className="section-icon">
          <Users size={42} />
        </div>

        <h2>Ciudadano encontrado</h2>

        <p>
          Información recuperada mediante el número de registro.
        </p>

        <div className="citizen-details">
          {[
            ["Número de registro", numeroRegistro],
            ["DNI", ciudadanoRegistro.dni],
            ["Nombres", ciudadanoRegistro.nombres],
            ["Apellidos", ciudadanoRegistro.apellidos],
            ["Nacionalidad", ciudadanoRegistro.nacionalidad],
            ["Lugar de nacimiento", ciudadanoRegistro.lugarNacimiento],
            ["Departamento", ciudadanoRegistro.departamento],
            ["Provincia", ciudadanoRegistro.provincia],
            ["Ciudad", ciudadanoRegistro.ciudad],
            ["Distrito", ciudadanoRegistro.distrito],
            ["Ubicación", ciudadanoRegistro.ubicacion],
            ["Teléfono", ciudadanoRegistro.telefono],
            ["Correo", ciudadanoRegistro.correo],
            ["Estado civil", ciudadanoRegistro.estadoCivil],
          ].map(([etiqueta, valor]) => (
            <div className="citizen-field" key={etiqueta}>
              <span>{etiqueta}</span>
              <strong>{valor || "No especificado"}</strong>
            </div>
          ))}
        </div>
      </div>
    ) : (
      <div className="search-result-empty">
        <Hash size={42} />
        <h2>Consulta por registro</h2>
        <p>
          Ingresa un número de registro para visualizar los datos del ciudadano.
        </p>
      </div>
    )}
  </section>










          ) : pagina === "salir" ? (
    <section className="placeholder-page">
      <Power size={48} />

      <h1>Salir del sistema</h1>

      <p>
        ¿Estás seguro de que deseas salir del sistema?
      </p>

      <div className="register-actions">
        <button
          className="register-clear"
          onClick={() => setPagina("inicio")}
        >
          Cancelar
        </button>

        <button
          className="register-submit"
          onClick={() => setPagina("finalizada")}
        >
          <Power size={19} />
          Confirmar salida
        </button>
      </div>
    </section>
  ) : pagina === "finalizada" ? (
    <section className="placeholder-page">
      <Power size={48} />

      <h1>Sesión finalizada</h1>

      <p>
        Has salido correctamente del sistema de Registro Ciudadano.
      </p>

      <button
        className="register-submit"
        onClick={() => setPagina("inicio")}
      >
        Volver a ingresar
      </button>
    </section>
  ) : (

          <section className="placeholder-page">
            {paginaActual && (
              <>
                <paginaActual.icono size={42} />
                <h1>{paginaActual.nombre}</h1>
                <p>
                  Aquí construiremos la interfaz de esta funcionalidad.
                </p>
                <button onClick={() => setPagina("inicio")}>
                  Volver al inicio
                </button>
              </>
            )}
          </section>
        )}
      </main>
    </div>
  );
}

export default App;
