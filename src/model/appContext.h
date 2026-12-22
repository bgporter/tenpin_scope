// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <JuceHeader.h>

#include "midi/capture/capture.h"
#include "persistentContext.h"
#include "runtimeContext.h"

struct AppContext : public cello::Object
{
    static const inline juce::Identifier type { "root" };

    /**
     * @brief Construct a new AppContext object. We create a default RuntimeContext
     * as a child of this object. After loading a PersistentContext object from disk,
     * we append it to this object as a child.

     * @param file The file to load the PersistentContext from. If the file does not
     * exist, we create it in the user application data directory.
     */
    AppContext (juce::File file)
    : cello::Object (type.toString (), nullptr)
    , runtimeContext (*this)
    {
        auto persistent { PersistentContext { file } };
        append (&persistent);
    }

    ~AppContext () = default;

    RuntimeContext runtimeContext;

    /// The capture, shared by every copy of this context.
    std::shared_ptr<scope::Capture> capture { std::make_shared<scope::Capture> () };
};
