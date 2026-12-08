// loader.cxx - OwlEdit: puente en C para el ILoader de Scintilla
//
// Scintilla puede armar un documento por partes (ILoader), sin una copia
// intermedia del archivo entero. La interfaz es de C++; estas tres
// funciones la dejan usar desde el resto del programa, que está en C.
//
// Copyright (C) 2026 Santiago Roland Alvarez (@asterismo)
//
// Este programa es software libre: podés redistribuirlo y/o modificarlo
// bajo los términos de la Licencia Pública General GNU publicada por la
// Free Software Foundation, versión 3 o (a tu elección) cualquier
// versión posterior. Se distribuye SIN NINGUNA GARANTÍA. Ver COPYING.

#include <cstddef>
#include "ILoader.h"

extern "C" {

// devuelve 0 si salió bien (SC_STATUS_OK) u otro código si no hubo memoria
int
owl_loader_add(void *loader, const char *data, ptrdiff_t length)
{
	try {
		return static_cast<Scintilla::ILoader *>(loader)->AddData(data, length);
	} catch (...) {
		return 2;   // SC_STATUS_BADALLOC
	}
}

// el documento terminado, para SCI_SETDOCPOINTER (después, SCI_RELEASEDOCUMENT)
void *
owl_loader_finish(void *loader)
{
	return static_cast<Scintilla::ILoader *>(loader)->ConvertToDocument();
}

// para abandonar la carga a mitad de camino
void
owl_loader_release(void *loader)
{
	static_cast<Scintilla::ILoader *>(loader)->Release();
}

}
