/* libt_tlsbig.so, for t_dltls: 64 KB of initial-exec thread-local data,
 * more than the default static TLS surplus holds. */
#define IE __attribute__((tls_model("initial-exec")))

__thread unsigned char big_block[65536] IE = { 5 };

int big_first(void)
{
	return big_block[0] + big_block[65535];
}
