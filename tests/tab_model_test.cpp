#include "browser/tab_model.h"
#include <cassert>
int main() {
    TabModel<int> tabs;
    tabs.cycle(true);
    assert(!tabs.erase(0) && !tabs.select(0));
    for (int i = 0; i < 25; ++i) tabs.append(i);
    assert(tabs.first() == 20 && tabs.active() == 24);
    tabs.cycle(false);
    assert(tabs.active() == 0);
    tabs.cycle(true);
    assert(tabs.active() == 24);
    tabs.erase(24);
    assert(tabs.active() == 23);
    tabs.select(10);
    tabs.erase(2);
    assert(tabs[tabs.active()] == 10);
    tabs.erase(12);
    assert(tabs[tabs.active()] == 10);
    tabs.erase(tabs.active());
    assert(tabs[tabs.active()] == 11);
    while (tabs.count()) {
        for (size_t i = 0; i < tabs.count(); ++i) {
            tabs.select(i);
            assert(tabs.first() <= i && i < tabs.first() + tabs.slots);
            assert(tabs.count() < tabs.slots || tabs.first() + tabs.slots <= tabs.count());
        }
        tabs.erase(tabs.active());
    }
    tabs.append(99);
    assert(tabs.active() == 0 && tabs[0] == 99);
    tabs.clear();
    assert(!tabs.count());
}
