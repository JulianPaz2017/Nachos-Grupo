#ifndef NACHOS_FILESYS_OPENFILEENTRY__HH
#define NACHOS_FILESYS_OPENFILEENTRY__HH


#include "filesys/rw_lock.hh"
#include "threads/semaphore.hh"

class OpenFileEntry {
public:
  OpenFileEntry(unsigned sector);

  ~OpenFileEntry();

  Lock* GetLock();

  bool GetPendingRemove();

  int GetRefCount();

  unsigned GetSector();

  void RemoveActive();

  void AddRefCount();

  void SubRefCount();

private:
  unsigned sector;         /// Sector donde se encuentra el FileHeader del archivo.
  int refCount;            /// Cuantos Open se llamaron sobre este archivo.
  bool pendingRemove;      /// Booleano que indica si se solicitó remover el archivo.
  RWLock *accessLock;
};

#endif