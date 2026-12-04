#pragma once

#include "scm_opcode_word.h"

#include <cstdint>
#include <type_traits>

namespace cleomod {
namespace scm_vm {

template <typename Script, typename Offered, typename Handler, typename Original>
std::int8_t DispatchScmOpcodeOrFallback(
    Script& script,
    std::uint16_t raw_opcode,
    Offered&& is_offered,
    Handler&& handler,
    Original&& original) {
    const ScmOpcodeWord word = DecodeScmOpcodeWord(raw_opcode);
    if (is_offered(word.opcode)) {
        using Byte = std::remove_pointer_t<decltype(script.m_pCurrentIP)>;
        using NotFlag = std::remove_reference_t<decltype(script.m_bNotFlag)>;
        {
            ScmOpcodeFrame<Byte> frame(script.m_pCurrentIP);
            const NotFlag previous_not_flag = script.m_bNotFlag;
            script.m_bNotFlag = static_cast<NotFlag>(word.negated ? 1 : 0);
            std::int8_t handled_result = 0;
            if (handler(script, word.opcode, &handled_result)) {
                frame.Commit();
                return handled_result;
            }
            script.m_bNotFlag = previous_not_flag;
        }
    }
    return original(script);
}

}  // namespace scm_vm
}  // namespace cleomod
