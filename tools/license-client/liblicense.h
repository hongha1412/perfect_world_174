#ifndef PERFECTWORLD_LIBLICENSE_H
#define PERFECTWORLD_LIBLICENSE_H

namespace GNET
{
class LicenseInterfaces
{
public:
    enum Feature
    {
        MAX_ONLINE,
        INIT_SERVICE,
        INVALID_LICENSE,
        GET_CONF_FILE,
        XOR_SIZE_MALLOC,
        DELETE_FREE,
        LUA_INIT,
        FREE_OCTETS,
        SLEEP_PROCESS,
        GET_ROLE_LIST,
        OOG_LIMITS,
        MAX_CONNECT,
        MAX_GAMEDATASEND,
        MAX_KEEP_ALIVE,
        LOAD_INVENTORY,
        LOAD_ROLE,
        SAVE_INVENTORY,
        SAVE_ROLE,
        LOAD_FACTION,
        LOAD_DOMAIN,
        LOAD_DOMAIN2,
        GSHOP_ADD_GOLD,
        MAX_ROLE_MEMBER,
        GET_FACTION,
        INIT_MYSQL,
        LOAD_STATE,
        LOAD_ELEMENTS_DATA,
        LOAD_TASK_DATA,
        LOAD_GSHOP_DATA,
        GET_ROLE,
        PUT_ROLE,
        MUTEX_SPINLOK,
        FEATURE_COUNT
    };

    static bool Init(const char *address,
                     unsigned short port,
                     const char *login,
                     const char *password,
                     const char *service,
                     int &result);
    static bool Enabled(Feature feature);
};
}

#define VM_BEGIN do {
#define VM_END } while (false);

#define LIC_GET_ROLE GNET::LicenseInterfaces::Enabled(GNET::LicenseInterfaces::GET_ROLE)
#define LIC_GET_ROLE_LIST GNET::LicenseInterfaces::Enabled(GNET::LicenseInterfaces::GET_ROLE_LIST)
#define LIC_INIT_MYSQL GNET::LicenseInterfaces::Enabled(GNET::LicenseInterfaces::INIT_MYSQL)
#define LIC_INIT_SERVICE GNET::LicenseInterfaces::Enabled(GNET::LicenseInterfaces::INIT_SERVICE)
#define LIC_LOAD_DOMAIN GNET::LicenseInterfaces::Enabled(GNET::LicenseInterfaces::LOAD_DOMAIN)
#define LIC_LOAD_DOMAIN2 GNET::LicenseInterfaces::Enabled(GNET::LicenseInterfaces::LOAD_DOMAIN2)
#define LIC_LOAD_FACTION GNET::LicenseInterfaces::Enabled(GNET::LicenseInterfaces::LOAD_FACTION)
#define LIC_LUA_INIT GNET::LicenseInterfaces::Enabled(GNET::LicenseInterfaces::LUA_INIT)
#define LIC_MAX_ONLINE GNET::LicenseInterfaces::Enabled(GNET::LicenseInterfaces::MAX_ONLINE)
#define LIC_OOG_LIMITS GNET::LicenseInterfaces::Enabled(GNET::LicenseInterfaces::OOG_LIMITS)
#define LIC_PUT_ROLE GNET::LicenseInterfaces::Enabled(GNET::LicenseInterfaces::PUT_ROLE)

#endif
