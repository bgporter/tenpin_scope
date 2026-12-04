#pragma once

#include <vector>

#include "midi/ci/ciMessage.h"

/// A typed CI view over bytes the caller keeps alive.
template <typename View> View ciView (const std::vector<uint8_t>& bytes, int group = 0)
{
    return View { scope::Message { scope::MessageType::ci, group, bytes } };
}
