/// Readers/writers lock.
///
/// Any number of readers may hold the lock at the same time, but a writer
/// holds it alone.  A waiting writer stops new readers from getting in.
///
/// It is NOT reentrant: a thread must not acquire it again (for reading or
/// writing) while it already holds it.

#ifndef NACHOS_THREADS_RWLOCK__HH
#define NACHOS_THREADS_RWLOCK__HH

class Lock;
class Semaphore;


class RWLock {
public:
  RWLock(const char *lName);

  /// No thread may be holding or waiting for the lock.
  ~RWLock();

  const char *GetName() const;

  void AcquireRead();
  void ReleaseRead();

  void AcquireWrite();
  void ReleaseWrite();

private:
  const char *name;

  /// Number of threads currently reading.
  unsigned readers;

  /// Protects `readers`.
  Lock *readersLock;

  /// Held by a writer while it waits and writes; readers just pass through.
  Lock *turnstile;

  /// 1 when nobody is reading or writing, 0 otherwise.
  Semaphore *roomEmpty;
};


#endif