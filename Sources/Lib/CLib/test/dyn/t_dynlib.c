/* t_dynlib: a program with a shared library of its own (libt_mylib.so,
 * DT_NEEDED), found through LD_LIBRARY_PATH; t_dlopen starts it.  It
 * ends 0 if the library's function and data were bound, 1 if not. */
extern int mylib_value;
int mylib_twice(int);

int main(void)
{
	return mylib_twice(21) == 42 && mylib_value == 7 ? 0 : 1;
}
