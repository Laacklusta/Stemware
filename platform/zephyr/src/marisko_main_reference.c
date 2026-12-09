/* Compile Marisko's proven control/power loop as a reference without making it
 * the active application entry point or replacing Zephyr's fatal handler. */
#define main marisko_reference_main
#define k_sys_fatal_error_handler marisko_reference_fatal_error_handler
#include "../marisko/main.c"
