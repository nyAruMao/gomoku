#pragma once

#include "params.hpp"

#include <utility>

class Player {
private:
    Params params_;
    bool first_; //black first
    bool ishuman_{};
public:
    u8 search_depth{10};

    explicit Player(bool ishuman = false, bool first = false, Params params = {})
        : params_(std::move(params)), first_(first), ishuman_(ishuman) {}

    bool isfirst() const {
        return first_;
    }

    bool ishuman() const {
        return ishuman_;
    }

    const Params &params() const {
        return params_;
    }
};
