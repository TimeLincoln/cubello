#include "runtime_product.h"

namespace RuntimeProduct {

const Descriptor& Active() noexcept {
    static constexpr Descriptor descriptor{Kind::BaseGame, "Cubello", "WPRE01"};
    return descriptor;
}

} // namespace RuntimeProduct
