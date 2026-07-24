#include "liblicense.h"

#include <cerrno>

namespace GNET
{
bool LicenseInterfaces::Init(const char *,
                             unsigned short,
                             const char *,
                             const char *,
                             const char *,
                             int &result)
{
    result = ENOSYS;
    return false;
}
}
