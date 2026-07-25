#include "liblicense.h"

#include "security.h"

#include <arpa/inet.h>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <dirent.h>
#include <ifaddrs.h>
#include <netdb.h>
#include <net/if.h>
#include <sys/random.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <ctime>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace
{
using Bytes = std::vector<unsigned char>;

constexpr uint32_t kWeek = 604800;
constexpr uint32_t kLicenseChallenge = 13000;
constexpr uint32_t kLicenseLogin = 13001;
constexpr uint32_t kLicenseLoginReply = 13002;
constexpr uint32_t kLicenseData = 13003;
constexpr uint32_t kLicenseDataReply = 13004;
constexpr uint32_t kLicenseQuit = 13012;
constexpr size_t kMaxPacketSize = 16384;
constexpr size_t kMinSystemInfoSize = 320;
constexpr size_t kMaxSystemInfoSize = 12000;

std::array<std::atomic_bool, GNET::LicenseInterfaces::FEATURE_COUNT> features{};

constexpr std::array<uint64_t, GNET::LicenseInterfaces::FEATURE_COUNT> kFeatureMagic = {
        0x5243552913673949, 0x2671412479023395, 0x5765430564805870, 0x7224234790788604,
        0x6437439885743474, 0x0379641751527009, 0x7689309051201725, 0x4481149329044112,
        0x0362473466514912, 0x1931424309300260, 0x1618747159750227, 0x9702983524376643,
        0x6112029798893124, 0x9363711272111649, 0x5118751138100293, 0x2882559354844277,
        0x0891079534054088, 0x0071129807718053, 0x3816673167545647, 0x9344173768373173,
        0x5421848473023697, 0x0020078364841397, 0x8572829626867564, 0x3630489945135488,
        0x1686472650761496, 0x1940729371909940, 0x6921268465340063, 0x2047187607503605,
        0x8186922762684760, 0x4762460956140763, 0x7091753581430488, 0x2651284427492635
};

void reset_features()
{
    for (std::atomic_bool &feature : features) feature.store(false, std::memory_order_relaxed);
}

void append_u32(Bytes &out, uint32_t value)
{
    value = htonl(value);
    const auto *bytes = reinterpret_cast<const unsigned char *>(&value);
    out.insert(out.end(), bytes, bytes + sizeof(value));
}

uint32_t read_u32(const Bytes &in, size_t &offset)
{
    if (offset + 4 > in.size()) throw EPROTO;
    uint32_t value;
    std::memcpy(&value, in.data() + offset, sizeof(value));
    offset += sizeof(value);
    return ntohl(value);
}

void append_compact(Bytes &out, uint32_t value)
{
    if (value < 0x80)
        out.push_back(static_cast<unsigned char>(value));
    else if (value < 0x4000)
    {
        out.push_back(static_cast<unsigned char>((value >> 8) | 0x80));
        out.push_back(static_cast<unsigned char>(value));
    }
    else if (value < 0x20000000)
    {
        append_u32(out, value | 0xc0000000);
    }
    else
    {
        out.push_back(0xe0);
        append_u32(out, value);
    }
}

void append_octets(Bytes &out, const Bytes &value)
{
    append_compact(out, static_cast<uint32_t>(value.size()));
    out.insert(out.end(), value.begin(), value.end());
}

Bytes read_octets(const Bytes &in, size_t &offset);

class Rc4
{
    std::array<unsigned char, 256> perm{};
    unsigned char index1 = 0;
    unsigned char index2 = 0;

public:
    void init(const Bytes &key)
    {
        if (key.empty()) throw EINVAL;
        for (size_t i = 0; i < perm.size(); ++i) perm[i] = static_cast<unsigned char>(i);
        unsigned char j = 0;
        for (size_t i = 0; i < perm.size(); ++i)
        {
            j = static_cast<unsigned char>(j + perm[i] + key[i % key.size()]);
            std::swap(perm[i], perm[j]);
        }
        index1 = index2 = 0;
    }

    void update(unsigned char *data, size_t size)
    {
        while (size--)
        {
            const unsigned char first = perm[++index1];
            const unsigned char second = perm[index2 += first];
            perm[index2] = first;
            perm[index1] = second;
            *data++ ^= perm[static_cast<unsigned char>(first + second)];
        }
    }
};

class Socket
{
    int fd = -1;
    Rc4 incoming;
    Rc4 outgoing;
    bool decrypt = false;
    bool encrypt = false;

    void recv_all(unsigned char *data, size_t size)
    {
        while (size)
        {
            const ssize_t count = ::recv(fd, data, size, 0);
            if (count < 0 && errno == EINTR) continue;
            if (count <= 0) throw count ? errno : ECONNRESET;
            if (decrypt) incoming.update(data, static_cast<size_t>(count));
            data += count;
            size -= static_cast<size_t>(count);
        }
    }

    uint32_t recv_compact()
    {
        unsigned char first;
        recv_all(&first, 1);
        if ((first & 0xe0) == 0xe0)
        {
            unsigned char bytes[4];
            recv_all(bytes, sizeof(bytes));
            return (uint32_t(bytes[0]) << 24) | (uint32_t(bytes[1]) << 16) |
                   (uint32_t(bytes[2]) << 8) | bytes[3];
        }
        if ((first & 0xc0) == 0xc0)
        {
            unsigned char bytes[3];
            recv_all(bytes, sizeof(bytes));
            return (uint32_t(first & 0x3f) << 24) | (uint32_t(bytes[0]) << 16) |
                   (uint32_t(bytes[1]) << 8) | bytes[2];
        }
        if (first & 0x80)
        {
            unsigned char second;
            recv_all(&second, 1);
            return (uint32_t(first & 0x3f) << 8) | second;
        }
        return first;
    }

public:
    ~Socket() { if (fd >= 0) ::close(fd); }

    void connect(const char *address, unsigned short port)
    {
        addrinfo hints{};
        hints.ai_family = AF_UNSPEC;
        hints.ai_socktype = SOCK_STREAM;
        addrinfo *addresses = nullptr;
        const std::string service = std::to_string(port);
        const int status = getaddrinfo(address, service.c_str(), &hints, &addresses);
        if (status) throw status == EAI_SYSTEM ? errno : EHOSTUNREACH;
        int last_error = ECONNREFUSED;
        for (addrinfo *current = addresses; current; current = current->ai_next)
        {
            fd = socket(current->ai_family, current->ai_socktype, current->ai_protocol);
            if (fd < 0) { last_error = errno; continue; }
            timeval timeout{10, 0};
            if (setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) != 0 ||
                setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout)) != 0)
            {
                last_error = errno;
                ::close(fd);
                fd = -1;
                continue;
            }
            if (::connect(fd, current->ai_addr, current->ai_addrlen) == 0) break;
            last_error = errno;
            ::close(fd);
            fd = -1;
        }
        freeaddrinfo(addresses);
        if (fd < 0) throw last_error;
    }

    void set_incoming_key(const Bytes &key) { incoming.init(key); decrypt = true; }
    void set_outgoing_key(const Bytes &key) { outgoing.init(key); encrypt = true; }

    void send_packet(uint32_t type, const Bytes &payload)
    {
        Bytes packet;
        append_compact(packet, type);
        append_octets(packet, payload);
        if (encrypt) outgoing.update(packet.data(), packet.size());
        size_t offset = 0;
        while (offset < packet.size())
        {
            const ssize_t count = ::send(fd, packet.data() + offset, packet.size() - offset, MSG_NOSIGNAL);
            if (count < 0 && errno == EINTR) continue;
            if (count <= 0) throw errno;
            offset += static_cast<size_t>(count);
        }
    }

    std::pair<uint32_t, Bytes> recv_packet()
    {
        const uint32_t type = recv_compact();
        const uint32_t size = recv_compact();
        if (size > kMaxPacketSize) throw EMSGSIZE;
        Bytes payload(size);
        recv_all(payload.data(), payload.size());
        return {type, std::move(payload)};
    }

    std::pair<uint32_t, Bytes> recv_login_packet(const Bytes &key)
    {
        unsigned char header[3];
        ssize_t count;
        do { count = ::recv(fd, header, sizeof(header), MSG_PEEK | MSG_WAITALL); }
        while (count < 0 && errno == EINTR);
        if (count <= 0) throw count ? errno : ECONNRESET;
        if (count == static_cast<ssize_t>(sizeof(header)) &&
            header[0] == 0xb2 && header[1] == 0xd4 && header[2] == 0x08)
            return recv_packet();
        set_incoming_key(key);
        return recv_packet();
    }
};

uint32_t read_compact(const Bytes &in, size_t &offset)
{
    if (offset >= in.size()) throw EPROTO;
    const unsigned char first = in[offset++];
    if ((first & 0xe0) == 0xe0) return read_u32(in, offset);
    if ((first & 0xc0) == 0xc0)
    {
        if (offset + 3 > in.size()) throw EPROTO;
        const uint32_t value = (uint32_t(first & 0x3f) << 24) |
                               (uint32_t(in[offset]) << 16) |
                               (uint32_t(in[offset + 1]) << 8) | in[offset + 2];
        offset += 3;
        return value;
    }
    if (first & 0x80)
    {
        if (offset >= in.size()) throw EPROTO;
        return (uint32_t(first & 0x3f) << 8) | in[offset++];
    }
    return first;
}

Bytes read_octets(const Bytes &in, size_t &offset)
{
    const uint32_t size = read_compact(in, offset);
    if (size > in.size() - offset) throw EPROTO;
    Bytes value(in.data() + offset, in.data() + offset + size);
    offset += size;
    return value;
}

Bytes bytes(const char *text)
{
    return Bytes(text, text + std::strlen(text));
}

GNET::Octets octets(const Bytes &value)
{
    return GNET::Octets(value.data(), value.size());
}

Bytes hmac_md5(const Bytes &key, const Bytes &first, const Bytes &second = {})
{
    GNET::HMAC_MD5Hash hash;
    GNET::Octets parameter = octets(key);
    GNET::Octets part1 = octets(first);
    GNET::Octets part2 = octets(second);
    GNET::Octets digest;
    hash.SetParameter(parameter);
    hash.Update(part1);
    if (!second.empty()) hash.Update(part2);
    hash.Final(digest);
    const auto *begin = static_cast<const unsigned char *>(digest.begin());
    return Bytes(begin, begin + digest.size());
}

void random_bytes(Bytes &value)
{
    size_t offset = 0;
    while (offset < value.size())
    {
        const ssize_t count = getrandom(value.data() + offset, value.size() - offset, 0);
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) throw errno;
        offset += static_cast<size_t>(count);
    }
}

void custom_crypt(Bytes &data, Bytes &key, uint32_t timestamp, bool decrypting)
{
    if (data.empty() || key.size() != 16) throw EINVAL;
    const uint32_t length = static_cast<uint32_t>(data.size());
    auto word = [&key](size_t offset) -> uint32_t {
        uint32_t value;
        std::memcpy(&value, key.data() + offset, sizeof(value));
        return value;
    };
    auto set_word = [&key](size_t offset, uint32_t value) {
        std::memcpy(key.data() + offset, &value, sizeof(value));
    };
    if (decrypting)
    {
        for (uint32_t j = length + 12; j >= 13; --j)
        {
            uint32_t value = 51 ^ j;
            for (unsigned char &byte : data) { value += byte; byte ^= 31; value += byte; }
            value *= 3001;
            set_word(0, word(0) ^ value ^ 0x2f8dd8e6 ^ timestamp);
            set_word(4, word(4) ^ value ^ 0x2374d869 ^ timestamp);
            set_word(8, word(8) ^ value ^ 0x3abbb4b6 ^ timestamp);
            set_word(12, word(12) ^ value ^ 0x03e8ab09 ^ timestamp);
            uint32_t q = 61 ^ j ^ length;
            value = 93 ^ j;
            for (unsigned char byte : data) { value ^= byte; q ^= value; --q; --value; }
            for (size_t i = 0; i < 16; ++i)
            {
                key[i] ^= data[i % length]; value ^= data[i % length]; q ^= data[i % length];
                key[i] ^= static_cast<unsigned char>(q); value ^= q; key[i] ^= static_cast<unsigned char>(value); ++value; ++q;
            }
            value = 31 ^ j ^ length;
            q = 51 ^ j;
            for (unsigned char byte : key) { q ^= byte; value ^= q; ++value; ++q; }
            for (size_t i = 0; i < length; ++i)
            {
                data[i] ^= key[i % 16]; value ^= key[i % 16]; q ^= key[i % 16];
                data[i] ^= static_cast<unsigned char>(value); q ^= value; data[i] ^= static_cast<unsigned char>(q); --value; --q;
            }
            for (size_t i = 0; i < 4; ++i) key[i] ^= 0x81;
        }
        return;
    }
    for (uint32_t j = 13; j < length + 13; ++j)
    {
        for (size_t i = 0; i < 4; ++i) key[i] ^= 0x81;
        uint32_t value = 31 ^ j ^ length;
        uint32_t q = 51 ^ j;
        for (unsigned char byte : key) { q ^= byte; value ^= q; ++value; ++q; }
        for (size_t i = 0; i < length; ++i)
        {
            data[i] ^= key[i % 16]; value ^= key[i % 16]; q ^= key[i % 16];
            data[i] ^= static_cast<unsigned char>(value); q ^= value; data[i] ^= static_cast<unsigned char>(q); --value; --q;
        }
        q = 61 ^ j ^ length;
        value = 93 ^ j;
        for (unsigned char byte : data) { value ^= byte; q ^= value; --q; --value; }
        for (size_t i = 0; i < 16; ++i)
        {
            key[i] ^= data[i % length]; value ^= data[i % length]; q ^= data[i % length];
            key[i] ^= static_cast<unsigned char>(q); value ^= q; key[i] ^= static_cast<unsigned char>(value); ++value; ++q;
        }
        value = 51 ^ j;
        for (unsigned char &byte : data) { value += byte; byte ^= 31; value += byte; }
        value *= 3001;
        set_word(0, word(0) ^ value ^ 0x2f8dd8e6 ^ timestamp);
        set_word(4, word(4) ^ value ^ 0x2374d869 ^ timestamp);
        set_word(8, word(8) ^ value ^ 0x3abbb4b6 ^ timestamp);
        set_word(12, word(12) ^ value ^ 0x03e8ab09 ^ timestamp);
    }
}

void check_quit(const std::pair<uint32_t, Bytes> &packet, int &result)
{
    if (packet.first != kLicenseQuit) return;
    if (packet.second.size() != 8) throw EPROTO;
    size_t offset = 0;
    read_u32(packet.second, offset);
    result = static_cast<int32_t>(read_u32(packet.second, offset));
    if (offset != packet.second.size()) throw EPROTO;
    throw EACCES;
}

void append_report_line(std::string &report, const std::string &line)
{
    if (report.size() >= kMaxSystemInfoSize) return;
    const size_t remaining = kMaxSystemInfoSize - report.size();
    report.append(line.data(), std::min(line.size(), remaining));
    if (report.size() < kMaxSystemInfoSize) report.push_back('\n');
}

std::string read_text_file(const std::string &path)
{
    std::ifstream input(path, std::ios::binary);
    if (!input) return {};
    std::ostringstream output;
    output << input.rdbuf();
    std::string value = output.str();
    while (!value.empty() && (value.back() == '\n' || value.back() == '\r')) value.pop_back();
    return value;
}

unsigned int ipv6_prefix_length(const sockaddr_in6 *mask)
{
    unsigned int prefix = 0;
    for (unsigned char byte : mask->sin6_addr.s6_addr)
    {
        for (unsigned int bit = 0; bit < 8; ++bit)
        {
            if ((byte & static_cast<unsigned char>(0x80u >> bit)) == 0) return prefix;
            ++prefix;
        }
    }
    return prefix;
}

std::string numeric_address(const sockaddr *address)
{
    if (!address) return {};
    char host[NI_MAXHOST];
    const socklen_t length = address->sa_family == AF_INET ? sizeof(sockaddr_in) : sizeof(sockaddr_in6);
    if (getnameinfo(address, length, host, sizeof(host), nullptr, 0, NI_NUMERICHOST) != 0) return {};
    return host;
}

Bytes collect_system_info()
{
    std::string report;
    append_report_line(report, "############### [SYSTEM_SERVER] BEGIN ###############");
    std::array<char, 256> hostname{};
    if (gethostname(hostname.data(), hostname.size() - 1) != 0) throw errno;
    append_report_line(report, std::string("host name: ") + hostname.data());
    append_report_line(report, "############### [SYSTEM_SERVER] END ###############");
    append_report_line(report, "############### [SYSTEM_NETWORK] BEGIN ###############");

    ifaddrs *addresses = nullptr;
    if (getifaddrs(&addresses) != 0) throw errno;
    std::vector<std::string> interfaces;
    for (ifaddrs *current = addresses; current; current = current->ifa_next)
        if (current->ifa_name && std::find(interfaces.begin(), interfaces.end(), current->ifa_name) == interfaces.end())
            interfaces.emplace_back(current->ifa_name);

    const int control_socket = socket(AF_INET, SOCK_DGRAM, 0);
    for (const std::string &name : interfaces)
    {
        append_report_line(report, "Interface " + name);
        const std::string mac = read_text_file("/sys/class/net/" + name + "/address");
        if (!mac.empty()) append_report_line(report, "Mac address: " + mac);
        if (control_socket >= 0)
        {
            ifreq request{};
            std::strncpy(request.ifr_name, name.c_str(), IFNAMSIZ - 1);
            if (ioctl(control_socket, SIOCGIFMTU, &request) == 0)
                append_report_line(report, "MTU: " + std::to_string(request.ifr_mtu));
        }
        for (ifaddrs *current = addresses; current; current = current->ifa_next)
        {
            if (!current->ifa_addr || name != current->ifa_name) continue;
            if (current->ifa_addr->sa_family == AF_INET)
            {
                const std::string address = numeric_address(current->ifa_addr);
                const std::string broadcast = numeric_address(current->ifa_broadaddr);
                const std::string netmask = numeric_address(current->ifa_netmask);
                if (!address.empty()) append_report_line(report, "Ip address: " + address);
                if (!broadcast.empty()) append_report_line(report, "Broadcast: " + broadcast);
                if (!netmask.empty()) append_report_line(report, "Netmask: " + netmask);
            }
            else if (current->ifa_addr->sa_family == AF_INET6)
            {
                const std::string address = numeric_address(current->ifa_addr);
                if (!address.empty())
                {
                    const auto *socket_address = reinterpret_cast<const sockaddr_in6 *>(current->ifa_addr);
                    const auto *mask = reinterpret_cast<const sockaddr_in6 *>(current->ifa_netmask);
                    const char *scope = IN6_IS_ADDR_LOOPBACK(&socket_address->sin6_addr)
                                            ? "Host" : (IN6_IS_ADDR_LINKLOCAL(&socket_address->sin6_addr) ? "Link" : "Global");
                    append_report_line(report, "IPv6 address: " + address + ", prefix: " +
                                                 std::to_string(mask ? ipv6_prefix_length(mask) : 0) + ", scope: " + scope);
                }
            }
        }
    }
    if (control_socket >= 0) ::close(control_socket);
    freeifaddrs(addresses);
    append_report_line(report, "############### [SYSTEM_NETWORK] END ###############");
    append_report_line(report, "############### [SYSTEM_PROCESS] BEGIN ###############");

    DIR *processes = opendir("/proc");
    if (!processes) throw errno;
    while (dirent *entry = readdir(processes))
    {
        const size_t length = std::strlen(entry->d_name);
        if (!length || !std::all_of(entry->d_name, entry->d_name + length,
                                    [](unsigned char value) { return std::isdigit(value); }))
            continue;
        std::ifstream input(std::string("/proc/") + entry->d_name + "/cmdline", std::ios::binary);
        if (!input) continue;
        std::string command((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
        while (!command.empty() && command.back() == '\0') command.pop_back();
        std::replace(command.begin(), command.end(), '\0', ' ');
        if (!command.empty()) append_report_line(report, std::string("pid: ") + entry->d_name + ":" + command);
        if (report.size() >= kMaxSystemInfoSize) break;
    }
    closedir(processes);
    append_report_line(report, "############### [SYSTEM_PROCESS] END ###############");
    if (report.size() < kMinSystemInfoSize) throw EPROTO;
    return Bytes(report.begin(), report.end());
}
void decode_features(const Bytes &data, uint32_t id, uint32_t week, uint32_t time_end, uint32_t ip_last)
{
    if (data.size() != 544) throw EPROTO;
    const uint32_t encoded_id = id ^ 0x000213fc;
    const uint32_t encoded_week = week ^ 0x2a833b11;
    const uint32_t encoded_time_end = time_end ^ 0x00000456;
    const uint32_t encoded_ip_last = ip_last ^ 0x2a812cbb;
    const uint64_t low_key = uint64_t(encoded_id) | (uint64_t(encoded_week) << 32);
    const uint64_t high_key = uint64_t(encoded_time_end) | (uint64_t(encoded_ip_last) << 32);
    for (size_t index = 0; index < GNET::LicenseInterfaces::FEATURE_COUNT; ++index)
    {
        uint64_t low, high;
        std::memcpy(&low, data.data() + 16 + index * 16, 8);
        std::memcpy(&high, data.data() + 24 + index * 16, 8);
        features[index].store(((low ^ low_key) == kFeatureMagic[index]) && (high == high_key), std::memory_order_relaxed);
    }
}
}

namespace GNET
{
bool LicenseInterfaces::Enabled(Feature feature)
{
    const int index = static_cast<int>(feature);
    return index >= 0 && index < FEATURE_COUNT &&
           features[static_cast<size_t>(index)].load(std::memory_order_relaxed);
}

bool LicenseInterfaces::Init(const char *address,
                             unsigned short port,
                             const char *login,
                             const char *password,
                             const char *service,
                             int &result)
{
    reset_features();
    result = 0;
    if (!address || !*address || !port || !login || !*login || !password || !*password || !service || !*service)
    {
        result = EINVAL;
        return false;
    }
    const Bytes login_plain = bytes(login);
    const Bytes password_bytes = bytes(password);
    const Bytes service_bytes = bytes(service);
    if (login_plain.size() > 64 || service_bytes.size() > 64 || password_bytes.size() > 128)
    {
        result = EMSGSIZE;
        return false;
    }
    for (unsigned char value : login_plain)
        if (!std::isalnum(value) && value != '_' && value != '=') { result = EINVAL; return false; }

    try
    {
        Socket socket;
        socket.connect(address, port);
        auto packet = socket.recv_packet();
        check_quit(packet, result);
        if (packet.first != kLicenseChallenge) throw EPROTO;
        size_t offset = 0;
        const Bytes challenge = read_octets(packet.second, offset);
        if (challenge.size() != 16 || offset != packet.second.size()) throw EPROTO;

        const uint32_t now = static_cast<uint32_t>(std::time(nullptr));
        const uint32_t week = now - now % kWeek;
        Bytes server_random(16);
        random_bytes(server_random);
        Bytes encrypted_login = login_plain;
        Bytes crypt_key = server_random;
        custom_crypt(encrypted_login, crypt_key, week, false);

        Bytes password_key;
        const uint32_t native_week = week;
        const auto *week_bytes = reinterpret_cast<const unsigned char *>(&native_week);
        password_key.insert(password_key.end(), week_bytes, week_bytes + 4);
        password_key.insert(password_key.end(), login_plain.begin(), login_plain.end());
        password_key.insert(password_key.end(), password_bytes.begin(), password_bytes.end());
        const Bytes rpc_password = hmac_md5(password_key, challenge);

        Bytes payload;
        append_octets(payload, encrypted_login);
        append_octets(payload, service_bytes);
        append_u32(payload, now);
        append_octets(payload, rpc_password);
        append_octets(payload, crypt_key);
        socket.send_packet(kLicenseLogin, payload);
        packet = socket.recv_login_packet(hmac_md5(login_plain, rpc_password, server_random));
        check_quit(packet, result);
        if (packet.first != kLicenseLoginReply) throw EPROTO;
        offset = 0;
        const uint32_t id = read_u32(packet.second, offset);
        const uint32_t version = read_u32(packet.second, offset);
        const uint32_t ip_last = read_u32(packet.second, offset);
        const uint32_t time_end = read_u32(packet.second, offset);
        const Bytes client_random = read_octets(packet.second, offset);
        if (client_random.size() != 16 || offset != packet.second.size()) throw EPROTO;
        socket.set_outgoing_key(hmac_md5(login_plain, rpc_password, client_random));

        const uint32_t native_values[] = {id, version, ip_last, time_end};
        const auto *key_begin = reinterpret_cast<const unsigned char *>(native_values);
        Bytes data_key(key_begin, key_begin + sizeof(native_values));
        Bytes request_data = collect_system_info();
        Bytes request_key = data_key;
        custom_crypt(request_data, request_key, week, false);
        payload.clear();
        append_u32(payload, id);
        append_octets(payload, request_key);
        append_octets(payload, request_data);
        socket.send_packet(kLicenseData, payload);

        packet = socket.recv_packet();
        check_quit(packet, result);
        if (packet.first != kLicenseDataReply) throw EPROTO;
        offset = 0;
        if (read_u32(packet.second, offset) != id) throw EPROTO;
        Bytes response_key = read_octets(packet.second, offset);
        if (response_key.size() != 16) throw EPROTO;
        Bytes license_data = read_octets(packet.second, offset);
        if (offset != packet.second.size()) throw EPROTO;
        custom_crypt(license_data, response_key, week, true);
        decode_features(license_data, id, week, time_end, ip_last);

        const uint32_t success = week * ip_last * version;
        payload.clear();
        append_u32(payload, id);
        append_u32(payload, success);
        socket.send_packet(kLicenseQuit, payload);
        packet = socket.recv_packet();
        if (packet.first != kLicenseQuit) throw EPROTO;
        offset = 0;
        if (read_u32(packet.second, offset) != id || read_u32(packet.second, offset) != success)
            throw EPROTO;
        if (offset != packet.second.size()) throw EPROTO;
        result = 0;
        return true;
    }
    catch (int error)
    {
        reset_features();
        if (!result) result = error;
        return false;
    }
    catch (...)
    {
        reset_features();
        result = ENOMEM;
        return false;
    }
}
}

#ifdef LICENSECLIENT_SELF_TEST
#include <cassert>
int main()
{
    Bytes compact;
    append_compact(compact, 13000);
    assert((compact == Bytes{0xb2, 0xc8}));
    Bytes plain{'h', 'e', 'l', 'l', 'o'};
    Bytes key(16, 7), encrypted = plain;
    custom_crypt(encrypted, key, 604800, false);
    assert((encrypted == Bytes{0x57, 0x98, 0xc4, 0x01, 0xc7}));
    assert((key == Bytes{0xef, 0x70, 0xbf, 0x2f, 0xf0, 0x79, 0x87, 0x62,
                         0x3a, 0x38, 0xf0, 0x0f, 0x1d, 0x3e, 0xe2, 0x96}));
    custom_crypt(encrypted, key, 604800, true);
    assert(encrypted == plain);
    Rc4 rc4;
    rc4.init(Bytes{'K', 'e', 'y'});
    Bytes rc4_data{'P', 'l', 'a', 'i', 'n', 't', 'e', 'x', 't'};
    rc4.update(rc4_data.data(), rc4_data.size());
    assert((rc4_data == Bytes{0xbb, 0xf3, 0x16, 0xe8, 0xd9, 0x40, 0xaf, 0x0a, 0xd3}));

    const uint32_t id = 11;
    const uint32_t week = 604800;
    const uint32_t time_end = 22;
    const uint32_t ip_last = 33;
    const uint64_t low_key = uint64_t(id ^ 0x000213fc) |
                             (uint64_t(week ^ 0x2a833b11) << 32);
    const uint64_t high_key = uint64_t(time_end ^ 0x00000456) |
                              (uint64_t(ip_last ^ 0x2a812cbb) << 32);
    Bytes license_data(544, 0);
    for (size_t index = 0; index < kFeatureMagic.size(); ++index)
    {
        const uint64_t low = kFeatureMagic[index] ^ low_key;
        std::memcpy(license_data.data() + 16 + index * 16, &low, sizeof(low));
        std::memcpy(license_data.data() + 24 + index * 16, &high_key, sizeof(high_key));
    }
    decode_features(license_data, id, week, time_end, ip_last);
    for (int index = 0; index < GNET::LicenseInterfaces::FEATURE_COUNT; ++index)
        assert(GNET::LicenseInterfaces::Enabled(static_cast<GNET::LicenseInterfaces::Feature>(index)));
    license_data[16] ^= 1;
    decode_features(license_data, id, week, time_end, ip_last);
    assert(!GNET::LicenseInterfaces::Enabled(GNET::LicenseInterfaces::MAX_ONLINE));
}
#endif
