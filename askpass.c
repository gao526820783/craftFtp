// SSH_ASKPASS helper for craftFtp: prints the session password to stdout so
// sftp.exe can authenticate without a key or interactive prompt. The password
// is passed via the CRAFTFTP_PASS environment variable, which is scoped to
// the child process only (not persisted in the parent or registry).
#include <stdio.h>
#include <stdlib.h>
int main(void){
    const char* p=getenv("CRAFTFTP_PASS");
    if(p&&*p) printf("%s\n",p);
    return 0;
}
