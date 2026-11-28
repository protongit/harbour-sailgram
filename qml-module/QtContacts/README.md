# QtContacts QML module (vendorizado)

Este directorio contiene el módulo QML `QtContacts` de Qt 5 / Sailfish OS:

- `libdeclarative_contacts.so`: plugin QML compilado para aarch64.
- `plugins.qmltypes` y `qmldir`: metadatos del módulo.

Se incluye porque algunas versiones de Sailfish OS no traen el módulo QML de
contactos instalado y Sailgram lo necesita para la integración con la agenda.
Procede de Qt/Sailfish OS y se distribuye bajo las licencias de Qt
(LGPLv3/GPLv2); consulta las fuentes de Qt y Sailfish OS para los términos
exactos. No se modifica el binario.
