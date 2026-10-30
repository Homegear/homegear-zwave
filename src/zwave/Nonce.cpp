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

#include "Nonce.h"


std::random_device NonceGenerator::RandomDevice;
std::mt19937 NonceGenerator::RandomGenerator(NonceGenerator::RandomDevice());


Nonce::Nonce()
{
    nonce[0] = 0; // invalid
    timestamp = std::chrono::steady_clock::now(); // might be updated later
}

Nonce::Nonce(const std::array<uint8_t, 8>& n)
    : nonce(n)
{
    timestamp = std::chrono::steady_clock::now(); // might be updated later
}


Nonce::~Nonce()
{
    //dtor
}


bool Nonce::Expired() const
{
    if (0 == nonce[0]) return true;

    std::chrono::steady_clock::time_point timenow = std::chrono::steady_clock::now();

    auto time_span = std::chrono::duration_cast<std::chrono::seconds>(timenow - timestamp);

    if (time_span.count() > 18) return true;

    return false;
}

void Nonce::GenerateNonce()
{
    // first byte in 1..0xFF
    std::uniform_int_distribution<int> uniform(1,0xFF);
    nonce[0] = uniform(NonceGenerator::RandomGenerator);

    // the others can be zero
    std::uniform_int_distribution<int> uniform0(0,0xFF);
    for (int i = 1; i < 8; ++i)
        nonce[i] = uniform0(NonceGenerator::RandomGenerator);

    timestamp = std::chrono::steady_clock::now();
}

void Nonce::SetTimestamp()
{
    timestamp = std::chrono::steady_clock::now();
}


NonceGenerator::NonceGenerator()
    : index(0)
{
}


Nonce& NonceGenerator::GenerateNonce()
{
    bool found;
    do
    {
        found = false;
        nonces[index].GenerateNonce();
        for (int i = 0; i < 8; ++i)
        {
            if (index == i) continue;

            if (nonces[i].GetId() == nonces[index].GetId())
            {
                found = true;
                break;
            }
        }
    }
    while(found);

    Nonce& res = nonces[index];

    if (++index > 7) index = 0;

    return res;
}

Nonce* NonceGenerator::GetNonce(uint8_t id)
{
    if (0 == id) return nullptr;

    for (int i = 0; i < 8; ++i)
        if (id == nonces[i].GetId()) return &nonces[i];

    return nullptr;
}

void NonceGenerator::SetTimestamp(uint8_t id)
{
    Nonce *n = GetNonce(id);
    if (n) n->SetTimestamp();
}

bool NonceGenerator::Expired(uint8_t id)
{
    const Nonce *n = GetNonce(id);
    if (n) return n->Expired();

    return true;
}


void NonceGenerator::ExpireAll()
{
    for (int i = 0; i < 8; ++i)
        nonces[i].Expire();
}
