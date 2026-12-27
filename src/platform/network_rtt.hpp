#pragma once

#include <optional>

class QTcpSocket;

/**
 * @brief Query the OS estimate of TCP round-trip time in milliseconds.
 *
 * Returns std::nullopt when the platform does not support the query, the socket
 * is invalid or disconnected, or the TCP stack has no RTT sample yet.
 */
std::optional<int> queryTcpRttMs(QTcpSocket *socket);
