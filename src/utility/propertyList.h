// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <JuceHeader.h>

#include <vector>

/**
    @class PropertyList
    @brief manages a list of (key, value) pairs used to send analytics properties.
 */
class PropertyList
{
public:
    using Property = std::pair<juce::Identifier, juce::var>;

    PropertyList (std::initializer_list<Property> props)
    : properties { props }
    {
    }

    using dataType       = std::vector<Property>;
    using iterator       = dataType::iterator;
    using const_iterator = dataType::const_iterator;

    iterator begin () { return properties.begin (); }
    iterator end () { return properties.end (); }
    const_iterator begin () const { return properties.begin (); }
    const_iterator end () const { return properties.end (); }

    /**
     *  @brief Append a new property to the end of the list
        @return false if we're trying to add more properties than MixPanel supports (255 total)
     */
    bool append (const Property& property)
    {
        if (properties.size () >= 255)
            return false;
        properties.push_back (property);
        return true;
    }

    bool append (const PropertyList& other)
    {
        if (properties.size () + other.properties.size () >= 255)
            return false;

        properties.insert (properties.end (), other.properties.begin (), other.properties.end ());
        return true;
    }

private:
    std::vector<Property> properties;
};