/*
 * mscanf.c
 *
 *  Created on: 25 Feb 2022
 *      Author: Marc.Lozarita
 */

//-------------------------------------------------------------------
// System Includes
//-------------------------------------------------------------------

#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <ctype.h>

//#include "stdio.h"
//#include "stdlib.h"
//#include "ctype.h"


//-------------------------------------------------------------------
// Local Includes
//-------------------------------------------------------------------

//-------------------------------------------------------------------
// Defines
//-------------------------------------------------------------------

//-------------------------------------------------------------------
// Global Data
//-------------------------------------------------------------------
//static const char *UART_INTERUPT_TAG_3 = "UART_INTERUPT_TASK";
//-------------------------------------------------------------------
// Public Functions
//-------------------------------------------------------------------

//-------------------------------------------------------------------
// Function     : scan_string
// Description  : Scan string for field
// Parameters   : str       source string
//                base      number base only 10 and 16 supported
//                value     parsed value
// Returns      : string pointer after scanning
// Caveats      : base 10 and 16 only
//-------------------------------------------------------------------
static char *scan_string (const char *str, int base, long *value)
{
//	ESP_EARLY_LOGI(UART_INTERUPT_TAG_3, "Scan String");

	int negative = 0;
	long v = 0;
	unsigned char *str_ptr = (unsigned char*) str;

	while (1)
	{
	  if (*str_ptr == 0)
	  {
	    // End of string
	    break;
	  }
	  else if (*str_ptr == '-')
	  {
	    negative = 1;
	  }
    else if (*str_ptr == '+')
    {
      negative = 0;
    }
	  else if (*str_ptr >= '0' && *str_ptr <= '9')
	  {
	    v = v * base + *str_ptr - '0';
	  }
    else if ((base == 16) && (*str_ptr >= 'a' && *str_ptr <= 'f'))
    {
      v = v * 16 + *str_ptr - 'a' + 10;
    }
    else if ((base == 16) && (*str_ptr >= 'A' && *str_ptr <= 'F'))
    {
      v = v * 16 + *str_ptr - 'A' + 10;
    }
	  else
	  {
	    return 0;
	  }
	  str_ptr++;
	}

	if (negative)
	  *value = -v;
	else
	  *value = v;
	return (char*) str_ptr;
}

//-------------------------------------------------------------------
// Public Functions
//-------------------------------------------------------------------

//-------------------------------------------------------------------
// Function     : msscanf
// Description  : parse string
// Parameters   : str       source string
//                fmt       format
//                ...       vargs
// Returns      : number of fields scanned
// Caveats      : base 10 and 16 only
//-------------------------------------------------------------------
int msscanf(const char *str, const char *fmt, ...)
{
//	ESP_EARLY_LOGI(UART_INTERUPT_TAG_3, "Mscanf");

	va_list ap;
	char *format_ptr = (char*)fmt;
	char *str_ptr = (char*)str;

	int *p_int;
	long *p_long;
	long value;

	va_start (ap, fmt);

	int ret = 0;

	while ((*format_ptr != 0x0) && (*str_ptr !=	0x0))
	{
		if (*format_ptr == '%')
		{
			format_ptr++;

			if (*format_ptr != 0x0)
			{
				switch (*format_ptr)
				{
				case 'd':	// expect an int
				case 'i':
					p_int = va_arg( ap, int *);
					str_ptr=scan_string(str_ptr, 10, &value);
					if (str_ptr==NULL) return EOF;
					*p_int = (int)value;
					ret ++;
					break;
				case 'D':
				case 'I': 	// expect a long
					p_long = va_arg( ap, long *);
					str_ptr=scan_string(str_ptr, 10, &value);
					if (str_ptr==NULL) return EOF;
					*p_long = value;
					ret ++;
					break;
				case 'x':	// expect an int in hexadecimal format
					p_int = va_arg( ap, int *);
					str_ptr=scan_string(str_ptr, 16, &value);
					if (str_ptr==NULL) return EOF;
					*p_int = (int)value;
					ret ++;
					break;
				case 'X':  // expect a long in hexadecimal format
					p_long = va_arg( ap, long *);
					str_ptr=scan_string(str_ptr, 16, &value);
					if (str_ptr==NULL) return EOF;
					*p_long = value;
					ret ++;
					break;
				}
			}
		}

		format_ptr++;
	}

	va_end (ap);

	return ret;
}

