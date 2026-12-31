#include <Core/Log.h>

using namespace CZ;

const CZLogger &TextInputLogger() noexcept
{
    static CZLogger logger { "TextInput", "CZ_TEXT_INPUT_LOG_LEVEL" };
    return logger;
}
