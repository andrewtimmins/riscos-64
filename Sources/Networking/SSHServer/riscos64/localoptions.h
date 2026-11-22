/* dropbear's options for RiscOS-64's SSHServer (Doc.Plans.SSH).
 * Read after upstream's default_options.h defaults are not yet set:
 * each line here wins.  Server only, inetd mode only: the module listens
 * and starts one dropbear -i task per connection (Doc.Plans.SSH 2). */

#define DROPBEAR_DEFPORT "22"
#define NON_INETD_MODE 0
#define INETD_MODE 1
#define DROPBEAR_REEXEC 0

/* Host keys in /etc/ssh, dropbear's format (Doc.Plans.SSH 4). */
#define DSS_PRIV_FILENAME     "/etc/ssh/dropbear_dss_host_key"
#define RSA_PRIV_FILENAME     "/etc/ssh/dropbear_rsa_host_key"
#define ECDSA_PRIV_FILENAME   "/etc/ssh/dropbear_ecdsa_host_key"
#define ED25519_PRIV_FILENAME "/etc/ssh/dropbear_ed25519_host_key"
#define DROPBEAR_DEFAULT_RSA_SIZE 3072
#define DROPBEAR_DELAY_HOSTKEY 0

/* Nothing forwarded (Doc.Plans.SSH 7, question 5). */
#define DROPBEAR_X11FWD 0
#define DROPBEAR_SVR_LOCALTCPFWD 0
#define DROPBEAR_SVR_REMOTETCPFWD 0
#define DROPBEAR_SVR_LOCALSTREAMFWD 0
#define DROPBEAR_SVR_REMOTESTREAMFWD 0
#define DROPBEAR_SVR_AGENTFWD 0
#define DROPBEAR_CLI_LOCALTCPFWD 0
#define DROPBEAR_CLI_REMOTETCPFWD 0
#define DROPBEAR_CLI_AGENTFWD 0
#define DROPBEAR_CLI_PROXYCMD 0
#define DROPBEAR_CLI_NETCAT 0

/* Algorithms (Doc.Plans.SSH 4). */
#define DROPBEAR_AES128 1
#define DROPBEAR_AES256 1
#define DROPBEAR_3DES 0
#define DROPBEAR_CHACHA20POLY1305 1
#define DROPBEAR_ENABLE_CTR_MODE 1
#define DROPBEAR_ENABLE_CBC_MODE 0
#define DROPBEAR_ENABLE_GCM_MODE 1
#define DROPBEAR_SHA1_HMAC 0
#define DROPBEAR_SHA2_256_HMAC 1
#define DROPBEAR_SHA2_512_HMAC 1
#define DROPBEAR_SHA1_96_HMAC 0
#define DROPBEAR_RSA 1
#define DROPBEAR_RSA_SHA1 0
#define DROPBEAR_DSS 0
#define DROPBEAR_ECDSA 0
#define DROPBEAR_ED25519 1
#define DROPBEAR_SK_KEYS 0
#define DROPBEAR_DH_GROUP14_SHA1 0
#define DROPBEAR_DH_GROUP14_SHA256 0
#define DROPBEAR_DH_GROUP16 0
#define DROPBEAR_DH_GROUP1 0
#define DROPBEAR_DH_GROUP1_CLIENTONLY 0
#define DROPBEAR_CURVE25519 1
#define DROPBEAR_SNTRUP761 1
#define DROPBEAR_MLKEM768 1
#define DROPBEAR_ECDH 0

/* Authentication (Doc.Plans.SSH 5): passwords by the Users module
 * (riscos64 patch to svr-authpasswd.c), keys from authorized_keys. */
#define DROPBEAR_SVR_PASSWORD_AUTH 1
#define DROPBEAR_SVR_PAM_AUTH 0
#define DROPBEAR_SVR_PUBKEY_AUTH 1
#define DROPBEAR_SVR_PUBKEY_OPTIONS 1
#define DROPBEAR_SVR_MULTIUSER 1
#define MAX_AUTH_TRIES 6
#define MAX_UNAUTH_PER_IP 3
#define MAX_UNAUTH_CLIENTS 3
#define AUTH_TIMEOUT 30
#define DO_HOST_LOOKUP 0
#define DO_MOTD 1
#define MOTD_FILENAME "/etc/motd"
#define DROPBEAR_USE_PRNGD 0
#define DROPBEAR_PIDFILE "/tmp/dropbear.pid"

/* The sftp subsystem: OpenSSH's sftp-server, in the module's ResourceFS
 * files (Resources:$.Resources.SSHServer.sftp-server). */
#define DROPBEAR_SFTPSERVER 1
#define SFTPSERVER_PATH "/Resources/Resources/SSHServer/sftp-server"

#define DEFAULT_PATH "/usr/local/bin:/usr/bin:/bin:/Resources/Resources/SSHServer"
#define DEFAULT_ROOT_PATH "/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin:/Resources/Resources/SSHServer"
#define LOG_COMMANDS 1
