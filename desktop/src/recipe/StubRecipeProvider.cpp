#include "recipe/StubRecipeProvider.h"

namespace bsv {

RecipeSnapshot StubRecipeProvider::current() const
{
    RecipeSnapshot snapshot;
    snapshot.loaded = false;
    snapshot.displayText = QStringLiteral("未加载");
    return snapshot;
}

} // namespace bsv
