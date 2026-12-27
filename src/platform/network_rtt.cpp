#include "network_rtt.hpp"

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
// clang-format off
#include <winsock2.h>
#include <windows.h>
#include <mstcpip.h>
// clang-format on
#elif defined(__linux__)
#include <netinet/tcp.h>
#include <sys/socket.h>
#endif

#include <QTcpSocket>
#include <QtGlobal>

namespace
{

std::optional<int> microsecondsToMilliseconds(quint64 microseconds)
{
	if (microseconds == 0)
		return std::nullopt;
	return static_cast<int>((microseconds + 500) / 1000);
}

} // namespace

std::optional<int> queryTcpRttMs(QTcpSocket *socket)
{
	if (!socket)
		return std::nullopt;

#if defined(_WIN32)
	const SOCKET nativeSocket = static_cast<SOCKET>(socket->socketDescriptor());
	if (nativeSocket == INVALID_SOCKET)
		return std::nullopt;

	TCP_INFO_v0 info{};
	DWORD version = 0;
	DWORD bytesReturned = 0;
	const int result = WSAIoctl(nativeSocket,
								SIO_TCP_INFO,
								&version,
								sizeof(version),
								&info,
								sizeof(info),
								&bytesReturned,
								nullptr,
								nullptr);
	if (result != 0)
		return std::nullopt;
	return microsecondsToMilliseconds(info.RttUs);
#elif defined(__linux__)
	const int descriptor = socket->socketDescriptor();
	if (descriptor < 0)
		return std::nullopt;

	tcp_info info{};
	socklen_t length = sizeof(info);
	if (getsockopt(descriptor, IPPROTO_TCP, TCP_INFO, &info, &length) != 0)
		return std::nullopt;
	return microsecondsToMilliseconds(info.tcpi_rtt);
#else
	Q_UNUSED(socket);
	return std::nullopt;
#endif
}
