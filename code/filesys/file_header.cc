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
    needed += 1 + fstIndirectionSectors; 
    remainingSectors -= fstIndirectionSectors;
    
    unsigned sndIndirectionSectors = DivRoundUp(remainingSectors, NUM_INDIRECT);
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

/// De-allocate all the space allocated for data blocks for this file.
///
/// * `freeMap` is the bit map of free disk sectors.
void
FileHeader::Deallocate(Bitmap *freeMap)
{
    ASSERT(freeMap != nullptr);

    unsigned remainingSectors = raw.numSectors;

    for (unsigned i = 0; i < remainingSectors; i++, remainingSectors--;) {
        ASSERT(freeMap->Test(raw.dataSectors[i]));  // ought to be marked!
        freeMap->Clear(raw.dataSectors[i]);
    }

    // TODO abstraer el comportamiento comun en una funcion para optimizar y mejorar la legibilidad.
    
    if (remainingSectors > 0) { // Quedan sectores en la tabla de primer indireccion
        char* fstTable;
        FetchTable(raw.fstIndirection, fstTable);

        for (unsigned i = 0; i < remainingSectors; i++, remainingSectors--;) {
            ASSERT(freeMap->Test(fstTable[i]));  
            freeMap->Clear(fstTable[i]);
        }

        ASSERT(freeMap->Test(fstTable));  
        freeMap->Clear(fstTable);
    }

    if (remainingSectors > 0) { // Quedan sectores en la tabla de segunda indireccion
        char* fstTable; 
        FetchTable(raw.sndIndirection, fstTable);

        for (unsigned i = 0; remainingSectors > 0; i++) {
            char * sndTable;
            FetchTable(fstTable[i], sndTable);

            for (unsigned j = 0; i < remainingSectors; j++, remainingSectors--;) {
                ASSERT(freeMap->Test(sndTable[i]));  
                freeMap->Clear(sndTable[i]);
            }

            ASSERT(freeMap->Test(sndTable));  
            freeMap->Clear(sndTable);
        }

        ASSERT(freeMap->Test(fstTable));  
        freeMap->Clear(fstTable);
    }
    
}

static void FetchTable(unsigned sector, char * data) { 
    synchDisk->ReadSector(sector, data);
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
    // TODO esto deberia cambiar para que incluya los valores de las tablas de DI
    return raw.dataSectors[offset / SECTOR_SIZE];
}

/// Return the number of bytes in the file.
unsigned
FileHeader::FileLength() const
{
    return raw.numBytes;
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
           "    block indexes: ",
           raw.numBytes);

    // TODO cambiar estos bucles para que agregue las tablas de DI
    for (unsigned i = 0; i < raw.numSectors; i++) {
        printf("%u ", raw.dataSectors[i]);
    }
    printf("\n");

    for (unsigned i = 0, k = 0; i < raw.numSectors; i++) {
        printf("    contents of block %u:\n", raw.dataSectors[i]);
        synchDisk->ReadSector(raw.dataSectors[i], data);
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
