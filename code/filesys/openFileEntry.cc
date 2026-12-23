#include "openFileEntry.hh"

OpenFileEntry::OpenFileEntry(unsigned sector) 
{
  this->sector = sector;
  this->refCount = 1;
  this->pendingRemove = false;
  this->accessLock = new Lock("OpenFileEntryLock");
}

OpenFileEntry::~OpenFileEntry() 
{
  delete this->accessLock;
}

Lock* 
OpenFileEntry::GetLock()
{
  return this->accessLock;
}

bool 
OpenFileEntry::GetPendingRemove()
{
  return this->pendingRemove;
}

int 
OpenFileEntry::GetRefCount()
{
  return this->refCount;
}

unsigned 
OpenFileEntry::GetSector()
{
  return this->sector;
}

void 
OpenFileEntry::RemoveActive() {
  this->pendingRemove = true;
}

void 
OpenFileEntry::AddRefCount()
{
  this->refCount += 1;
}

void 
OpenFileEntry::SubRefCount()
{
  this->refCount -= 1;
}