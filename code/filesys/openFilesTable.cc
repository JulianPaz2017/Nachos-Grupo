#include "openFilesTable.hh"

OpenFilesTable::OpenFilesTable() {
  tableLock = new Lock("OpenFilesEntryLock");
}

OpenFilesTable::~OpenFilesTable() {

  ASSERT(table.IsEmpty());

  delete this->tableLock;
}

bool
OpenFilesTable::Close(OpenFileEntry* openFileEntry) {
  // Tomamos el lock
  tableLock->Acquire();

  // Valor de retorno
  bool remove = false;

  // Obtenemos los campos de la entrada
  int refCount = openFileEntry->GetRefCount();
  bool pendingRemove = openFileEntry->GetPendingRemove();
  unsigned sector = openFileEntry->GetSector();

  // Nos fijamos que este número siempre sea positivo
  ASSERT(refCount > 0);

  // Si la cantidad de referencias llega a 0, borramos la entrada de la tabla
  int indexEntry = this->Find(sector);

  // Chequeamos que el índice sea mayor a 0, no es posible tomar acción por una entrada no existente
  ASSERT(indexEntry >= 0);

  openFileEntry->SubRefCount();
  if (openFileEntry->GetRefCount() == 0) {
    OpenFileEntry* removedOpenFileEntry = table.Remove(indexEntry);

    delete openFileEntry;

    // Si 'pendingRemove = True', hay que liberar los sectores
    if (pendingRemove) {
      remove = true;
    }
  } 

  // Soltamos el lock
  tableLock->Release();

  return remove;
}

bool
OpenFilesTable::MarkRemove(unsigned sector) {
  // Tomamos el lock
  tableLock->Acquire();

  // Valor de retorno
  bool markRemove = false;

  // Buscamos la entrada en la tabla
  int index = this->Find(sector);

  // Si la entrada se encuentra en la tabla, la marcamos para borrar
  if (index >= 0) {
    // Obtenemos la entrada
    OpenFileEntry* openFileEntry = table.Get(index);

    // La marcamos y cambiamos el valor de retorno a true
    openFileEntry->RemoveActive();
    markRemove = true;
  }

  // Soltamos el lock
  tableLock->Release();

  return markRemove;
}

OpenFileEntry *
OpenFilesTable::Open(unsigned sector) {
  // Tomamos el lock
  tableLock->Acquire();

  // Valor de retorno
  OpenFileEntry * openFileEntry = nullptr;

  // Buscamos si ya existe una entrada con este sector
  int index = this->Find(sector);

  // Si no existe una entrada, la creamos y la agregamos
  if (index < 0) {
    openFileEntry = new OpenFileEntry(sector);

    if (table.Add(openFileEntry) == -1) {
      delete openFileEntry;
      openFileEntry = nullptr;
    }
  }
  // Si existe dicha entrada, aumentamos la cantidad de referencias (siempre que pendingRemove sea False)
  else {
    openFileEntry = table.Get(index);
    
    bool pendingRemove = openFileEntry->GetPendingRemove();

    if (!pendingRemove) openFileEntry->AddRefCount();

    // Devolvemos null ya que no se abrió el archivo
    else openFileEntry = nullptr;
  }

  // Soltamos el lock
  tableLock->Release();

  return openFileEntry;
}

int 
OpenFilesTable::Find(unsigned sector) {
  // Este método supone que ya se tomó el lock de la tabla

  // Iteramos en toda la tabla hasta el final
  for (unsigned idx = 0; idx < Table<OpenFileEntry *>::SIZE; idx++) {
    if (table.HasKey(idx) && table.Get(idx)->GetSector() == sector) {
        return idx;
    }
  }

  // Retornamos -1 si no encontramos una entrada con dicho sector
  return -1:
}