#include "rw_lock.hh"
#include "lock.hh"
#include "semaphore.hh"
#include "lib/utility.hh"


RWLock::RWLock(const char *lName)
{
    name        = lName;
    readers     = 0;
    readersLock = new Lock("RWLock readers");
    turnstile   = new Lock("RWLock turnstile");
    roomEmpty   = new Semaphore("RWLock room empty", 1);
}

RWLock::~RWLock()
{
    ASSERT(readers == 0);
    delete readersLock;
    delete turnstile;
    delete roomEmpty;
}

const char *
RWLock::GetName() const
{
    return name;
}

void
RWLock::AcquireRead()
{
    // Wait here if a writer is waiting or writing.
    turnstile->Acquire();
    turnstile->Release();

    readersLock->Acquire();
    readers++;
    if (readers == 1) {
        roomEmpty->P();  // The first reader keeps writers out.
    }
    readersLock->Release();
}

void
RWLock::ReleaseRead()
{
    readersLock->Acquire();
    ASSERT(readers > 0);
    readers--;
    if (readers == 0) {
        roomEmpty->V();  // The last reader lets writers in.
    }
    readersLock->Release();
}

void
RWLock::AcquireWrite()
{
    turnstile->Acquire();  // Stop new readers.
    roomEmpty->P();        // Wait for the current ones to leave.
}

void
RWLock::ReleaseWrite()
{
    roomEmpty->V();
    turnstile->Release();
}