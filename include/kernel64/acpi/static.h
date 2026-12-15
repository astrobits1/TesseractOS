#ifndef KERNEL64_ACPI_STATIC_H
#define KERNEL64_ACPI_STATIC_H
#include <common/acpi.h>

int acpi_static_init(void* root_descriptor, enum ACPI_ROOT_DESC_TYPE type);
void* acpi_static_get_table(const char* signature);

#endif
