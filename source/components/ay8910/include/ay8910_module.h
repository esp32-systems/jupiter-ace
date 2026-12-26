// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      ay8910_module.h
//      Purpose :   AY-3-8910 Programmable Sound Generator
//      Date :      12th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include <stdint.h>
#include <stdbool.h>

void AYReset(void);                                                                 // Registers cleared : silent.
void AYSelect(uint8_t reg);                                                         // Latch the register number.
uint8_t AYSelected(void);                                                           // The latched register number.
void AYWrite(uint8_t data);                                                         // Write the latched register.
uint8_t AYRead(void);                                                               // Read it (ports : what was written).
uint8_t AYGetRegister(int reg);
float AYRun(uint32_t cycles);                                                       // The Z80's : its average level in them
