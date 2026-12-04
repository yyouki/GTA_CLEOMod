#include "runtime/cleo_vm/script_list_operations.h"

#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "CHECK failed: %s\\n", #x); std::abort(); } } while (false)

namespace {
struct Node {
    Node* m_pNext = nullptr;
    Node* m_pPrev = nullptr;
    int value = 0;
};

void TestDetachHeadMiddleTailAndAppend() {
    Node a{}, b{}, c{}, d{};
    a.value=1; b.value=2; c.value=3; d.value=4;
    a.m_pNext=&b; b.m_pPrev=&a; b.m_pNext=&c;
    c.m_pPrev=&b; c.m_pNext=&d; d.m_pPrev=&c;
    Node* head=&a;
    CHECK(cleomod::scm_vm::DetachScriptFromList(head,&b));
    CHECK(head==&a && a.m_pNext==&c && c.m_pPrev==&a);
    CHECK(b.m_pNext==nullptr && b.m_pPrev==nullptr);
    CHECK(cleomod::scm_vm::AppendScriptToList(head,&b));
    CHECK(d.m_pNext==&b && b.m_pPrev==&d && b.m_pNext==nullptr);
    CHECK(!cleomod::scm_vm::AppendScriptToList(head,&b));
    CHECK(cleomod::scm_vm::DetachScriptFromList(head,&a));
    CHECK(head==&c && c.m_pPrev==nullptr);
    CHECK(cleomod::scm_vm::DetachScriptFromList(head,&b));
    CHECK(d.m_pNext==nullptr && d.m_pPrev==&c);
}

void TestEmptyAndMissing() {
    Node a{}, b{};
    Node* head=nullptr;
    CHECK(!cleomod::scm_vm::DetachScriptFromList(head,&a));
    CHECK(cleomod::scm_vm::AppendScriptToList(head,&a));
    CHECK(head==&a);
    CHECK(!cleomod::scm_vm::DetachScriptFromList(head,&b));
    CHECK(cleomod::scm_vm::DetachScriptFromList(head,&a));
    CHECK(head==nullptr);
    CHECK(cleomod::scm_vm::AppendScriptToList(head,&b));
    CHECK(head==&b);
}

void TestCycleGuard() {
    Node a{}, b{}, c{}, detached{};
    a.m_pNext=&b; b.m_pPrev=&a; b.m_pNext=&c; c.m_pPrev=&b;
    c.m_pNext=&b;
    Node* head=&a;
    CHECK(!cleomod::scm_vm::DetachScriptFromList(head,&detached,3U));
    CHECK(!cleomod::scm_vm::AppendScriptToList(head,&detached,3U));
}
}
int main() {
    TestDetachHeadMiddleTailAndAppend();
    TestEmptyAndMissing();
    TestCycleGuard();
    return 0;
}
