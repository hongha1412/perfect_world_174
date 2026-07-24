#ifndef PERFECTWORLD_FAIL_CLOSED_LIBLICENSE_H
#define PERFECTWORLD_FAIL_CLOSED_LIBLICENSE_H

namespace GNET
{
class LicenseInterfaces
{
public:
    static bool Init(const char *address,
                     unsigned short port,
                     const char *login,
                     const char *password,
                     const char *service,
                     int &result);
};
}

#define VM_BEGIN do {
#define VM_END } while (false);

#define LIC_GET_ROLE false
#define LIC_GET_ROLE_LIST false
#define LIC_INIT_MYSQL false
#define LIC_INIT_SERVICE false
#define LIC_LOAD_DOMAIN false
#define LIC_LOAD_DOMAIN2 false
#define LIC_LOAD_FACTION false
#define LIC_LUA_INIT false
#define LIC_MAX_ONLINE false
#define LIC_OOG_LIMITS false
#define LIC_PUT_ROLE false

#endif
