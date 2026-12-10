#pragma once

#include "recipe/IRecipeProvider.h"

namespace bsv {

class StubRecipeProvider final : public IRecipeProvider {
public:
    RecipeSnapshot current() const override;
};

} // namespace bsv
