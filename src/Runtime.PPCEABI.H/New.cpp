/* Runtime.PPCEABI.H/New.cpp: 0x800E31D4-0x800E324C (Metrowerks runtime New.cp). operator new is dead-stripped by the
   linker; only the weak std::exception methods its bad_alloc vtable instantiates survive, plus its string literals. */
#include <types.h>
#include <NMWException.h>

/* ---- from new ---- */
namespace std {

class bad_alloc : public exception {
public:
    bad_alloc() throw() {}
    virtual ~bad_alloc() throw() {}
    virtual const char* what() const { return "bad_alloc"; }
};

typedef void (*new_handler)();

new_handler __new_handler;

} // namespace std

extern "C" void* malloc(size_t);

void* operator new(size_t size) throw(std::bad_alloc) {
    void* p;

    while ((p = malloc(size)) == 0) {
        if (std::__new_handler) {
            std::__new_handler();
        } else {
            throw std::bad_alloc();
        }
    }
    return p;
}
