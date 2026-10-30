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

#include "ZWAVEDevice.h"

namespace ZWAVEXml
{

ZWAVEDevice::ZWAVEDevice()
    : key(0)
{
    //ctor
}

ZWAVEDevice::~ZWAVEDevice()
{
    //dtor
}

ZWAVEDevice::ZWAVEDevice(const ZWAVEDevice& other)
    : key(other.key), name(other.name), help(other.help), comment(other.comment)
{
    //copy ctor

}

ZWAVEDevice& ZWAVEDevice::operator=(const ZWAVEDevice& rhs)
{
    if (this == &rhs) return *this; // handle self assignment
    //assignment operator

    key = rhs.key;
    name = rhs.name;
    help = rhs.help;
    comment = rhs.comment;

    return *this;
}


void ZWAVEDevice::Parse(rapidxml::xml_node *node)
{
    for (rapidxml::xml_attribute *attr = node->first_attribute(); attr; attr = attr->next_attribute())
    {
        std::string attrname = attr->name();
        std::string value = attr->value();

        if (attrname == "key")
        {
            key = (uint8_t)std::stoi(value, 0, 16);
        }
        else if (attrname == "name")
        {
            name = value;
        }
        else if (attrname == "help")
        {
            help = value;
        }
        else if (attrname == "comment")
        {
            comment = value;
        }
    }

}

}
