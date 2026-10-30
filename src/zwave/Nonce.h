/* Copyright 2013-2019 Homegear GmbH
 *
 * Homegear is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Homegear is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Homegear.  If not, see <http://www.gnu.org/licenses/>.
 *
 * In addition, as a special exception, the copyright holders give
 * permission to link the code of portions of this program with the
 * OpenSSL library under certain conditions as described in each
 * individual source file, and distribute linked combinations
 * including the two.
 * You must obey the GNU General Public License in all respects
 * for all of the code used other than OpenSSL.  If you modify
 * file(s) with this exception, you may extend this exception to your
 * version of the file(s), but you are not obligated to do so.  If you
 * do not wish to do so, delete this exception statement from your
 * version.  If you delete this exception statement from all source
 * files in the program, then also delete it here.
 */

#ifndef NONCE_H
#define NONCE_H

#include <cstdint>


#include <chrono>
#include <array>
#include <random>

class Nonce
{
public:
    Nonce();
    explicit Nonce(const std::array<uint8_t, 8>& n);
    virtual ~Nonce();

    std::chrono::steady_clock::time_point timestamp;
    std::array<uint8_t, 8> nonce;

    bool Expired() const;

    void Expire()
    {
        nonce[0] = 0;
    }

    void GenerateNonce();

    void SetTimestamp();
    uint8_t GetId() const
    {
        return nonce[0];
    }
};


// there should be one / node or perhaps / node, endpoint pair

class NonceGenerator
{
public:
    NonceGenerator();

    Nonce& GenerateNonce();
    Nonce* GetNonce(uint8_t id);
    void SetTimestamp(uint8_t id);
    bool Expired(uint8_t id);

    void ExpireAll();

    static std::random_device RandomDevice;
    static std::mt19937 RandomGenerator;

protected:
    std::array<Nonce, 8> nonces;
    int index;
};

#endif // NONCE_H
