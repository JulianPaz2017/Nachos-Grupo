#ifndef NACHOS_FILESYS_OPENFILESTABLE__HH
#define NACHOS_FILESYS_OPENFILESTABLE__HH

#include "openFileEntry.hh"
#include "threads/lock.hh"
#include "lib/table.hh"

class OpenFilesTable {

public:
  OpenFilesTable();

  ~OpenFilesTable();

  /// Busca la entrada del archivo cuyo header está en `sector`. Si no existe
  /// la crea, y en ambos casos suma una referencia.
  OpenFileEntry *Open(unsigned sector);

  /// Suelta una referencia. Si era la última, saca la entrada de la tabla y
  /// la borra. Devuelve true si además había un Remove pendiente, o sea, si
  /// el llamador tiene que liberar los sectores del archivo.
  bool Close(OpenFileEntry *entry);

  /// Marca el archivo para borrar cuando se cierre. Devuelve true si estaba
  /// abierto; si devuelve false, el llamador libera los sectores de inmediato.
  bool MarkRemove(unsigned sector);
  
  private:
  
  int Find(unsigned sector);
  
  Table<OpenFileEntry *> table;
  Lock *tableLock;
};



#endif /* NACHOS_FILESYS_OPENFILESTABLE__HH */