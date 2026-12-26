/// Routines for managing the disk file header (in UNIX, this would be called
/// the i-node).
///
/// The file header is used to locate where on disk the file's data is
/// stored.  We implement this as a fixed size table of pointers -- each
/// entry in the table points to the disk sector containing that portion of
/// the file data (in other words, there are no indirect or doubly indirect
/// blocks). The table size is chosen so that the file header will be just
/// big enough to fit in one disk sector,
///
/// Unlike in a real system, we do not keep track of file permissions,
/// ownership, last modification date, etc., in the file header.
///
/// A file header can be initialized in two ways:
///
/// * for a new file, by modifying the in-memory data structure to point to
///   the newly allocated data blocks;
/// * for a file already on disk, by reading the file header from disk.
///
/// Copyright (c) 1992-1993 The Regents of the University of California.
///               2016-2021 Docentes de la Universidad Nacional de Rosario.
/// All rights reserved.  See `copyright.h` for copyright notice and
/// limitation of liability and disclaimer of warranty provisions.


#include "file_header.hh"
#include "threads/system.hh"

#include <ctype.h>
#include <stdio.h>


static void FetchTable(unsigned sector, char * data) { 
    synchDisk->ReadSector(sector, data);
}

/// Reserve `count` sectors and store their numbers in `table`.
///
/// The caller must have checked that there is enough free space.
static void
AllocateSectors(Bitmap *freeMap, unsigned *table, unsigned count)
{
    for (unsigned i = 0; i < count; i++) {
        table[i] = freeMap->Find();
    }
}
 
/// Initialize a fresh file header for a newly created file.  Allocate data
/// blocks (and the indirection tables they need) out of the map of free disk
/// blocks.  Return false if there are not enough free blocks to accomodate
/// the new file.
///
/// * `freeMap` is the bit map of free disk sectors.
/// * `fileSize` is the size of the file in bytes.
// ? Lo dejamos con fileSize o lo inicializamos siempre a 0 como dice el apunte?
bool
FileHeader::Allocate(Bitmap *freeMap, unsigned fileSize)
{
    ASSERT(freeMap != nullptr);
 
    if (fileSize > MAX_FILE_SIZE) {
        return false;
    }
 
    raw.numBytes = fileSize;
    raw.numSectors = DivRoundUp(fileSize, SECTOR_SIZE);
 
    // Iteramos la cantidad de sectores restantes necesarios.
    unsigned remainingSectors = raw.numSectors;
    // Cuantos sectores se necesitan en total
    unsigned needed = 0;

    unsigned directSectors = remainingSectors < NUM_DIRECT ? remainingSectors : NUM_DIRECT;
    needed += directSectors;
    remainingSectors -= directSectors;

    unsigned fstIndirectionSectors = remainingSectors < NUM_INDIRECT ? remainingSectors : NUM_INDIRECT;
    if (fstIndirectionSectors > 0) 
        needed += 1 + fstIndirectionSectors;
    remainingSectors -= fstIndirectionSectors;
    
    unsigned sndIndirectionSectors = DivRoundUp(remainingSectors, NUM_INDIRECT);
    if (sndIndirectionSectors > 0)
        needed += 1 + sndIndirectionSectors + (sndIndirectionSectors * NUM_INDIRECT);
    
 
    if (freeMap->CountClear() < needed) {
        return false;  // Not enough space.
    }
 
    // Alojamos los sectores directos.
    AllocateSectors(freeMap, raw.dataSectors, directSectors);
 
    // Alojamos los sectores de primera indireccion, si las usa.
    if (fstIndirectionSectors > 0) {
        unsigned table[NUM_INDIRECT] = {};
        raw.fstIndirection = freeMap->Find();
        AllocateSectors(freeMap, table, fstIndirectionSectors);
        synchDisk->WriteSector(raw.fstIndirection, (char *) table);
        // TODO writeSector es necesario aca?
    }
 
    // Alojamos los sectores de la segunda indireccion, si las usa.
    if (remainingSectors > 0) {
        unsigned first[NUM_INDIRECT] = {};
        raw.sndIndirection = freeMap->Find();
 
        for (unsigned i = 0; i < sndIndirectionSectors; i++) {
            unsigned second[NUM_INDIRECT] = {};
            unsigned count = remainingSectors < NUM_INDIRECT ? remainingSectors
                                                      : NUM_INDIRECT;
            first[i] = freeMap->Find();
            AllocateSectors(freeMap, second, count);
            synchDisk->WriteSector(first[i], (char *) second);
            // TODO writeSector es necesario aca?
            remainingSectors -= count;
        }
        synchDisk->WriteSector(raw.sndIndirection, (char *) first);
        // TODO writeSector es necesario aca?
    }
 
    return true;
}

// Libera `count` sectores listados en `table`.
static void
FreeSectors(Bitmap *freeMap, const unsigned *table, unsigned count)
{
    for (unsigned i = 0; i < count; i++) {
        ASSERT(freeMap->Test(table[i]));
        freeMap->Clear(table[i]);
    }
}

/// De-allocate all the space allocated for data blocks for this file.
///
/// * `freeMap` is the bit map of free disk sectors.
void
FileHeader::Deallocate(Bitmap *freeMap)
{
    ASSERT(freeMap != nullptr);

    unsigned remaining = raw.numSectors;

    // Sectores directos.
    unsigned direct = remaining < NUM_DIRECT ? remaining : NUM_DIRECT;
    FreeSectors(freeMap, raw.dataSectors, direct);
    remaining -= direct;

    // Primera indirección.
    if (remaining > 0) {
        unsigned table[NUM_INDIRECT];
        FetchTable(raw.fstIndirection, (char *) table);

        unsigned count = remaining < NUM_INDIRECT ? remaining : NUM_INDIRECT;
        FreeSectors(freeMap, table, count);
        remaining -= count;

        ASSERT(freeMap->Test(raw.fstIndirection));
        freeMap->Clear(raw.fstIndirection);
    }

    // Segunda indirección.
    if (remaining > 0) {
        unsigned first[NUM_INDIRECT];
        FetchTable(raw.sndIndirection, (char *) first);

        for (unsigned i = 0; remaining > 0; i++) {
            unsigned second[NUM_INDIRECT];
            FetchTable(first[i], (char *) second);

            unsigned count = remaining < NUM_INDIRECT ? remaining : NUM_INDIRECT;
            FreeSectors(freeMap, second, count);
            remaining -= count;

            ASSERT(freeMap->Test(first[i]));
            freeMap->Clear(first[i]);
        }

        ASSERT(freeMap->Test(raw.sndIndirection));
        freeMap->Clear(raw.sndIndirection);
    }
}

/// Fetch contents of file header from disk.
///
/// * `sector` is the disk sector containing the file header.
void
FileHeader::FetchFrom(unsigned sector)
{
    synchDisk->ReadSector(sector, (char *) &raw);
}

/// Write the modified contents of the file header back to disk.
///
/// * `sector` is the disk sector to contain the file header.
void
FileHeader::WriteBack(unsigned sector)
{
    synchDisk->WriteSector(sector, (char *) &raw);
}

/// Return which disk sector is storing a particular byte within the file.
/// This is essentially a translation from a virtual address (the offset in
/// the file) to a physical address (the sector where the data at the offset
/// is stored).
///
/// * `offset` is the location within the file of the byte in question.
unsigned
FileHeader::ByteToSector(unsigned offset)
{
    unsigned index = offset / SECTOR_SIZE;

    // Sector directos.
    if (index < NUM_DIRECT) {
        return raw.dataSectors[index];
    }

    index -= NUM_DIRECT;

    // Primera indirección 
    if (index < NUM_INDIRECT) {
        unsigned table[NUM_INDIRECT];
        FetchTable(raw.fstIndirection, (char *) table);
        return table[index];
    }
    index -= NUM_INDIRECT;

    // Segunda indirección
    ASSERT(index < NUM_INDIRECT * NUM_INDIRECT);

    unsigned first[NUM_INDIRECT];
    FetchTable(raw.sndIndirection, (char *) first);

    unsigned second[NUM_INDIRECT];
    FetchTable(first[index / NUM_INDIRECT], (char *) second);

    return second[index % NUM_INDIRECT];
}

/// Return the number of bytes in the file.
unsigned
FileHeader::FileLength() const
{
    return raw.numBytes;
}

/// Cantidad de tablas de segundo nivel que usa un archivo de `sectors` sectores de datos.
static unsigned
SecondLevelTables(unsigned sectors)
{
    if (sectors <= NUM_DIRECT + NUM_INDIRECT) {
        return 0;
    }
    return DivRoundUp(sectors - NUM_DIRECT - NUM_INDIRECT, NUM_INDIRECT);
}

/// Cantidad de sectores de tablas que usa un archivo de `sectors` sectores de datos.
static unsigned
TableSectors(unsigned sectors)
{
    unsigned tables = 0;
    if (sectors > NUM_DIRECT) {
        tables += 1;  // Tabla de primera indirección.
    }
    if (sectors > NUM_DIRECT + NUM_INDIRECT) {
        tables += 1 + SecondLevelTables(sectors);  // Raíz + tablas de segundo nivel.
    }
    return tables;
}

bool
FileHeader::Extend(Bitmap *freeMap, unsigned numBytes)
{
    ASSERT(freeMap != nullptr);

    unsigned newBytes = raw.numBytes + numBytes;
    if (newBytes > MAX_FILE_SIZE) {
        return false;
    }

    unsigned oldSectors = raw.numSectors;
    unsigned newSectors = DivRoundUp(newBytes, SECTOR_SIZE);

    // Si entra en el último sector ya asignado, solo cambia el tamaño.
    if (newSectors == oldSectors) {
        raw.numBytes = newBytes;
        return true;
    }

    // Sectores de datos nuevos + tablas nuevas.
    unsigned needed = (newSectors - oldSectors)
                      + TableSectors(newSectors) - TableSectors(oldSectors);
    if (freeMap->CountClear() < needed) {
        return false;  // No se modificó nada.
    }

    for (unsigned idx = oldSectors; idx < newSectors; idx++) {
        unsigned sector = freeMap->Find();
        unsigned i = idx;

        // Zona directa.
        if (i < NUM_DIRECT) {
            raw.dataSectors[i] = sector;
            continue;
        }
        i -= NUM_DIRECT;

        // Primera indirección.
        if (i < NUM_INDIRECT) {
            unsigned table[NUM_INDIRECT] = {};
            if (i == 0) {
                raw.fstIndirection = freeMap->Find();  // Primera vez: se crea la tabla.
            } else {
                FetchTable(raw.fstIndirection, (char *) table);
            }
            table[i] = sector;
            // TODO ver si esto se puede cambiar para que haga la escritura al final de todo
            synchDisk->WriteSector(raw.fstIndirection, (char *) table);
            continue;
        }
        i -= NUM_INDIRECT;

        // Segunda indirección.
        unsigned first[NUM_INDIRECT] = {};
        bool firstChanged = false;
        if (i == 0) {
            raw.sndIndirection = freeMap->Find();
            firstChanged = true;
        } else {
            FetchTable(raw.sndIndirection, (char *) first);
        }

        unsigned f = i / NUM_INDIRECT;  // Qué tabla de segundo nivel.
        unsigned s = i % NUM_INDIRECT;  // Qué entrada dentro de ella.

        unsigned second[NUM_INDIRECT] = {};
        if (s == 0) {
            first[f] = freeMap->Find();  // Hay que crear una tabla de segundo nivel.
            firstChanged = true;
        } else {
            FetchTable(first[f], (char *) second);
        }

        second[s] = sector;

        // TODO ver si esto se puede cambiar para que haga la escritura al final de todo
        synchDisk->WriteSector(first[f], (char *) second);
        if (firstChanged) {
            // TODO ver si esto se puede cambiar para que haga la escritura al final de todo
            synchDisk->WriteSector(raw.sndIndirection, (char *) first);
        }
    }

    raw.numBytes = newBytes;
    raw.numSectors = newSectors;
    return true;
}


/// Print the contents of the file header, and the contents of all the data
/// blocks pointed to by the file header.
void
FileHeader::Print(const char *title)
{
    char *data = new char [SECTOR_SIZE];

    if (title == nullptr) {
        printf("File header:\n");
    } else {
        printf("%s file header:\n", title);
    }

    printf("    size: %u bytes\n"
           "    sectors: %u\n",
           raw.numBytes, raw.numSectors);

    // Sectores de las tablas de indirección, si el archivo las usa.
    if (raw.numSectors > NUM_DIRECT) {
        printf("    first indirection table: sector %u\n", raw.fstIndirection);
    }
    if (raw.numSectors > NUM_DIRECT + NUM_INDIRECT) {
        printf("    second indirection table: sector %u\n", raw.sndIndirection);
    }

    printf("    block indexes: ");
    for (unsigned i = 0; i < raw.numSectors; i++) {
        printf("%u ", ByteToSector(i * SECTOR_SIZE));
    }
    printf("\n");

    for (unsigned i = 0, k = 0; i < raw.numSectors; i++) {
        unsigned sector = ByteToSector(i * SECTOR_SIZE);
        printf("    contents of block %u:\n", sector);
        synchDisk->ReadSector(sector, data);
        for (unsigned j = 0; j < SECTOR_SIZE && k < raw.numBytes; j++, k++) {
            if (isprint(data[j])) {
                printf("%c", data[j]);
            } else {
                printf("\\%X", (unsigned char) data[j]);
            }
        }
        printf("\n");
    }
    delete [] data;
}

const RawFileHeader *
FileHeader::GetRaw() const
{
    return &raw;
}
