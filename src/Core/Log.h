#ifndef TEXTINPUT_LOG_H
#define TEXTINPUT_LOG_H

#include <CZ/Core/CZLogger.h>

/// Text Input's logger (CZ_TEXT_INPUT_LOG_LEVEL).
#define Log TextInputLogger()

/// See Log.
const CZ::CZLogger &TextInputLogger() noexcept;

#endif // TEXTINPUT_LOG_H
