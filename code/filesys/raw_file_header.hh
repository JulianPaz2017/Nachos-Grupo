/// Copyright (c) 1992-1993 The Regents of the University of California.
///               2016-2021 Docentes de la Universidad Nacional de Rosario.
/// All rights reserved.  See `copyright.h` for copyright notice and
/// limitation of liability and disclaimer of warranty provisions.

#ifndef NACHOS_FILESYS_RAWFILEHEADER__HH
#define NACHOS_FILESYS_RAWFILEHEADER__HH


#include "machine/disk.hh"

// El numero de entradas que tendra la tabla de primera y segunda indireccion (32 entradas) 
static const unsigned NUM_INDIRECT = SECTOR_SIZE / sizeof(int);

// ! Lo que hay que hacer es lo siguiente: quitarle 2 entradas a dataSectors, y agregar 2 unsigned a sectores 
// ! donde se encuentra la primera y la segunda indireccion respectivamente.
static const unsigned NUM_DIRECT
  = (SECTOR_SIZE - 4 * sizeof (int)) / sizeof (int);
const unsigned MAX_FILE_SIZE = NUM_DIRECT * SECTOR_SIZE + (NUM_INDIRECT * SECTOR_SIZE) + (NUM_INDIRECT * NUM_INDIRECT * SECTOR_SIZE);
// Esto es: 
// 28 enteros que apuntan a sectores de informacion + 
// 32 enteros que apuntan a sectores de informacion + 
// 32 enteros que apuntan a arrays con 32 enteros cada uno que apuntan a sectores de informacion

struct RawFileHeader {
    unsigned numBytes;  ///< Number of bytes in the file.
    unsigned numSectors;  ///< Number of data sectors in the file.
    unsigned dataSectors[NUM_DIRECT];  ///< Disk sector numbers for each data
                                       ///< block in the file.
    unsigned fstIndirection; //! Numero de sector de la tabla de primera indireccion 
    unsigned sndIndirection; //! Numero de sector de la tabla de segunda indireccion 
};


#endif
