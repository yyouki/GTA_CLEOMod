#pragma once

#include <cstddef>

namespace cleomod {
namespace scm_vm {

template <typename Script>
bool DetachScriptFromList(
    Script*& head, Script* target, std::size_t maximum_nodes = 4096U) noexcept {
    if (target == nullptr) return false;
    Script* previous = nullptr;
    Script* current = head;
    std::size_t visited = 0U;
    while (current != nullptr && current != target &&
           visited < maximum_nodes) {
        previous = current;
        current = current->m_pNext;
        ++visited;
    }
    if (current != target) return false;

    Script* next = target->m_pNext;
    if (previous != nullptr) previous->m_pNext = next;
    else head = next;
    if (next != nullptr) next->m_pPrev = previous;
    target->m_pNext = nullptr;
    target->m_pPrev = nullptr;
    return true;
}

template <typename Script>
bool AppendScriptToList(
    Script*& head, Script* target, std::size_t maximum_nodes = 4096U) noexcept {
    if (target == nullptr || target->m_pNext != nullptr ||
        target->m_pPrev != nullptr) {
        return false;
    }
    if (head == nullptr) {
        head = target;
        return true;
    }

    Script* current = head;
    std::size_t visited = 0U;
    while (current != nullptr && visited < maximum_nodes) {
        if (current == target) return false;
        if (current->m_pNext == nullptr) {
            current->m_pNext = target;
            target->m_pPrev = current;
            return true;
        }
        current = current->m_pNext;
        ++visited;
    }
    return false;
}

}  // namespace scm_vm
}  // namespace cleomod
