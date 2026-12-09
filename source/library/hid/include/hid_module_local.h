// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      hid_module_local.h
//      Purpose :   Gamepad, internal
//      Date :      9th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk)
//
// *******************************************************************************************
// *******************************************************************************************
 
#pragma once

extern HIDGAMEPAD gp;

void HIDProcessGenericReport(USBREPORT *r);

//
//      Generic drivers (mostly gamepad ?)
//
void HIDGeneric_081f_e401(USBREPORT *r);
