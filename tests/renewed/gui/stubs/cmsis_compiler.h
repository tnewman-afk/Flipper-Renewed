#pragma once
/* Host build: no CMSIS. The GUI code never enters a critical section. */
#define __get_PRIMASK() 0U
#define __get_IPSR()    0U
