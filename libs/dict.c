#include <assert.h>
#include <stdlib.h>
#include <stdint.h>

#include "../nob.h"

// TODO: hash function
// int dict_hash(char *type, void *key);
// TODO: simillar API like tsoding's dynamic array

#define LOAD_FACTOR 0.65

typedef struct {
    // int hash;
    int key;
    int val;
} Dict_Item;

typedef struct {
    int *addr;
    Dict_Item *items;
    size_t count;
    size_t capacity;
} Dict;

typedef enum {
    NONE,
    SOME,
} Option_Tag;

typedef struct {
    Option_Tag option;
    int        val;
} Option_Int;

Option_Int dict_addr(Dict dict, int key) {
    
    // srand(0);
    for (
        int j = 0, i = (key % dict.capacity);
        j < dict.capacity;
        ++j,
        // i = (5 * i + 1 + rand()) % dict.capacity; // pseudo random probe, need modification
        i = (i + 1) % dict.capacity // linear probe
    ) {
        int addr = dict.addr[i];
        if (addr == -1)                  return (Option_Int){ NONE, i };
        if (dict.items[addr].key == key) return (Option_Int){ SOME, i };
    }
    return (Option_Int){ NONE, -1 };
}

void dict_alloc(Dict *dict, size_t capacity) {
    free(dict->addr);
    dict->addr = malloc(capacity * sizeof(int));
    assert(dict->addr != NULL && "Dict alloc fail: Buy more ram");
    dict->items = realloc(dict->items, capacity * sizeof(Dict_Item));
    assert(dict->items != NULL && "Dict alloc fail: Buy more ram");
    dict->capacity = capacity;
    for (size_t i = 0; i < capacity; ++i) {
        dict->addr[i] = -1; 
    }
    // re-calculate the key location
    for (size_t i = 0; i < dict->count; ++i) {
        Option_Int addr = dict_addr(*dict, dict->items[i].key);
        if ( addr.val >= 0 ) dict->addr[addr.val] = i;
    }
}

void dict_free(Dict *dict) {
    if (dict->capacity == 0) return;
    free(dict->items);
    free(dict->addr);
    dict->count = 0;
    dict->capacity = 0;
}


Option_Int dict_get(Dict dict, int key) {
    if (dict.count == 0) return (Option_Int) { .option = NONE };
    Option_Int i_addr = dict_addr(dict, key);
    switch (i_addr.option) {
        case NONE: return (Option_Int) { .option = NONE }; break;
        case SOME: return (Option_Int) { .option = SOME, .val = dict.items[dict.addr[i_addr.val]].val }; break;
    }
}

void dict_set(Dict *dict, int key, int val) {
    // init
    if (dict->count == 0) dict_alloc(dict, 8);
    
    Option_Int i_addr = dict_addr(*dict, key);

    switch (i_addr.option) {
        case SOME: 
            dict->items[dict->addr[i_addr.val]].val = val;
            break;
        case NONE:
            assert(i_addr.val >= 0 && "No Space for Dict");
            dict->addr[i_addr.val] = dict->count; 
            dict->items[dict->count++] = (Dict_Item) { key, val };
            break;
    }
 
    // resize
    if ((float)dict->count / (float)dict->capacity > LOAD_FACTOR) dict_alloc(dict, dict->capacity * 2);
}

// TODO
// void dict_del(Dict *dict, int key) {}

// Generalized
// make custom struct:
// ```C
// typedef struct {
//     struct {
//         Key_Type key, // need hashable, or expand the DICT_ID macro below
//         Val_Type val,
//     } *items;
//     int *addr;
//     size_t count;
//     size_t capacity;
// } Custom_Dict
// ```
// Usage:
// ```C
// Custom_Dict x = {};
// DICT_SET(&x, key, val);
// Option_Val option_val = DICT_GET(x, key);
// DICT_FREE(&x);
// ```

#define HM_ID(X) _Generic((X), \
    uint32_t:    hm_hash_u32,  \
    String_View: hm_hash_sv    \
)(X, 0)

typedef enum {
    HM_EMPTY_SLOT = -1,
    HM_DELET_SLOT = -2,
} Hash_Map_Tag;

uint32_t hm_hash_u32(uint32_t key, const uint32_t seed) {
    uint32_t hash = seed;
    hash += (key + 48);
    hash += (hash << 10);
    hash ^= (hash >> 6);

    hash += (hash << 3);
    hash ^= (hash >> 11);
    hash += (hash << 15);
    return hash;
}

uint32_t hm_hash_sv(String_View key, const uint32_t seed) {
    uint32_t hash = seed;
    for (size_t i = 0; i < key.count; ++i) {
        hash += key.items[i];
        hash += (hash << 10);
        hash ^= (hash >> 6);
    }

    hash += (hash << 3);
    hash ^= (hash >> 11);
    hash += (hash << 15);
    return hash;
}

typedef struct {
    // API name
    String_View *keys;
    String_View *vals;
    // API type-name
    int32_t *offsets;
    uint32_t *hash_keys;
    size_t count;
    size_t capacity;
} SV_SV_Hash_Map;

// Initial capacity of a hash map
#ifndef HM_INIT_CAP
#define HM_INIT_CAP 256
#endif

typedef struct {
    Option_Tag option;
    uint32_t   val;
} Option_U32;

#define UNWRAP(X) (assert((X).option != NONE), (X).val)

Option_U32 hm_offseti(SV_SV_Hash_Map hm, String_View key) {
    uint32_t hash_key = HM_ID(key);
    for (size_t j = 0; j < (hm).capacity; ++j) {
        uint32_t offseti = (hash_key + j) % (hm).capacity; // linear probe
        int32_t offset = (hm).offsets[offseti];
        if (offset == HM_EMPTY_SLOT || sv_eq((hm).keys[offset], key)) return (Option_U32){ SOME, offseti };
    }
    return (Option_U32) { NONE };
}

void hm_free(SV_SV_Hash_Map *hm) {
    if ((hm)->capacity == 0) return;
    free((hm)->hash_keys);
    free((hm)->keys);
    free((hm)->vals);
    free((hm)->offsets);
    (hm)->hash_keys = nullptr;
    (hm)->keys      = nullptr;
    (hm)->vals      = nullptr;
    (hm)->offsets   = nullptr;
    (hm)->count     = 0;
    (hm)->capacity  = 0;
}

void hm_reserve(SV_SV_Hash_Map *hm, size_t expected_capacity) {
    // do {
        if (expected_capacity > hm->capacity) {
            if ((hm)->capacity == 0) {
                (hm)->capacity = HM_INIT_CAP;
            }
            while ((expected_capacity) > (hm)->capacity) {
                (hm)->capacity *= 2;
            }
            (hm)->keys = realloc((hm)->keys, (hm)->capacity * sizeof(*(hm)->keys));
            (hm)->vals = realloc((hm)->vals, (hm)->capacity * sizeof(*(hm)->vals));
            free((hm)->offsets);
            (hm)->offsets = malloc((hm)->capacity * sizeof(*(hm)->offsets));
            (hm)->hash_keys = realloc((hm)->hash_keys, (hm)->capacity * sizeof(*(hm)->hash_keys));
            assert((hm)->keys != NULL && (hm)->vals != NULL && (hm)->offsets != NULL && (hm)->hash_keys && "Buy more RAM lol");
            for (size_t i = 0; i < (hm)->capacity; ++i) {
                (hm)->offsets[i] = HM_EMPTY_SLOT;
            }
            for (size_t i = 0; i < (hm)->count; ++i) {
                uint32_t offseti = UNWRAP(hm_offseti(*(hm), (hm)->keys[i]));
                (hm)->offsets[offseti] = i;
            }
        }
    // } while(0)
}

void hm_set(SV_SV_Hash_Map *hm, String_View key, String_View val) {
    uint32_t hash_key = HM_ID(key);
    hm_reserve((hm), (hm)->count + 1);
    uint32_t offseti = UNWRAP(hm_offseti(*(hm), key));
    int32_t index = (hm)->offsets[offseti];
    if (index == HM_EMPTY_SLOT || (hm)->hash_keys[index] != hash_key || !sv_eq((hm)->keys[index], key)) {
        (hm)->keys[(hm)->count] = key;
        (hm)->vals[(hm)->count] = val;
        (hm)->hash_keys[(hm)->count] = hash_key;
        (hm)->offsets[offseti] = (hm)->count;
        (hm)->count++;
    }
    (hm)->vals[(hm)->offsets[offseti]] = val;
}

typedef struct {
    Option_Tag option;
    String_View val;
} Option_SV;

Option_SV hm_get(SV_SV_Hash_Map hm, String_View key) {
    if ((hm).count == 0) return (Option_SV) { NONE };
    Option_U32 option_offseti = hm_offseti(hm, key);
    if (option_offseti.option == NONE) return (Option_SV) { NONE };
    uint32_t offseti = option_offseti.val;
    int32_t index = hm.offsets[offseti];
    if (index == HM_EMPTY_SLOT) return (Option_SV) { NONE };
    return (Option_SV) { SOME, hm.vals[index] };
}

// #define DICT_DEBUG_MAIN
#ifdef DICT_DEBUG_MAIN

#define NOB_IMPLEMENTATION
#include "../nob.h"
#include <stdio.h>
#include <math.h>

#define PROF
#include "./prof.c"

void dict_print(Dict dict) {
    printf("[count: %zu, capacity: %zu]\n", dict.count, dict.capacity);
    printf("{\n");
    for (size_t i = 0; i < dict.count; ++i) {
        printf("addr = %d\t    %d: %d\n", dict_addr(dict, dict.items[i].key).val, dict.items[i].key, dict.items[i].val);
        // printf("    %d: %d\n", dict.items[i].key, dict.items[i].val);
    }
    printf("}\n");
}

int fib(int n) {
    if (n <= 2) return 1;
    return fib(n-1) + fib(n-2);
}

Dict __fib_cache = {0};
int fib_cache(int n) {
    Option_Int result = dict_get(__fib_cache, n);
    switch (result.option) {
        case SOME: return result.val; break;
        case NONE:
            if (n<=2) {
                dict_set(&__fib_cache, n, 1);
                return 1;
            } else {
                dict_set(&__fib_cache, n, fib_cache(n-1) + fib_cache(n-2));
                return dict_get(__fib_cache, n).val;
            }
            break;
    }
}

void hm_get_print(SV_SV_Hash_Map hm, String_View key) {
    Option_SV val = hm_get(hm, key);
    switch (val.option) {
        case NONE: printf("hm["SV_Fmt"] = NONE\n", SV_Arg(key)); break;
        case SOME: printf("hm["SV_Fmt"] = "SV_Fmt"\n", SV_Arg(key), SV_Arg(val.val)); break;
    }
}
void hm_debug(SV_SV_Hash_Map hm) { TODO("hash map debug info"); }

int main(void) {
    printf("Hash Map Test\n");
    
    SV_SV_Hash_Map hm = {};

    printf("Empyt Hash_Map get test\n");

    hm_get_print(hm, SVLIT("Not Existed Key"));

    printf("hm_set test, duplicate set key \"Hello\" \n");
    hm_set(&hm, SVLIT("Hello"), SVLIT("ALEX"));
    hm_set(&hm, SVLIT("Hello"), SVLIT("World!"));
    hm_set(&hm, SVLIT("中文"), SVLIT("也可以"));

    printf("hm_get test\n");
    printf("hm[Hello] = "SV_Fmt"\n", SV_Arg(UNWRAP(hm_get(hm, SVLIT("Hello")))));
    printf("hm[中文] = "SV_Fmt"\n", SV_Arg(UNWRAP(hm_get(hm, SVLIT("中文")))));

    printf("Add 1000 key test\n");
    for (uint32_t i = 0; i < 1000; ++i) {
        String_Builder k = {}, v = {};
        sb_appendf(&k, "%d", i);
        sb_appendf(&v, "%d", i * i);
        String_View key = { .count = k.count, .items = k.items };
        String_View val = { .count = v.count, .items = v.items };
        hm_set(&hm, key, val);
    }

    for (uint32_t i = 500; i < 505; ++i) {
        String_Builder k = {};
        sb_appendf(&k, "%d", i);
        String_View key = { .count = k.count, .items = k.items };
        printf("hm[%u] = "SV_Fmt"\n", i, SV_Arg(UNWRAP(hm_get(hm, key))));
    }
    printf("hm_free test\n");

    hm_free(&hm);
    hm_free(&hm); // multiple times
    hm_free(&hm); // multiple times
    hm_free(&hm); // multiple times
    hm_free(&hm); // multiple times

    hm_set(&hm, SVLIT("New Key After Free"), SVLIT("Hello Hash Map"));
    hm_get_print(hm, SVLIT("New Key After Free"));

    return 0;
    
    begin_clock("Dict Random test"); {    
        Dict dict = {0};
        for (int i = 0; i < 19; ++i) {
            dict_set(&dict, i*i, i);
        }

        dict_set(&dict, 0, 69);
        dict_set(&dict, 69, 420);
    
        for (int i = 3; i < 10; ++i) {
            dict_set(&dict, (int)pow(2.0, (double)i), i);
        }

        dict_print(dict);

        printf("dict[0]:%s(%d)\n", dict_get(dict, 0).option ? "SOME" : "NONE" , dict_get(dict, 0).val);
        printf("dict[4]:%s(%d)\n", dict_get(dict, 4).option ? "SOME" : "NONE" , dict_get(dict, 4).val);
        printf("dict[9]:%s(%d)\n", dict_get(dict, 9).option ? "SOME" : "NONE" , dict_get(dict, 9).val);
        printf("dict[3]:%s(%d)\n", dict_get(dict, 3).option ? "SOME" : "NONE" , dict_get(dict, 3).val);
        printf("dict[69]:%s(%d)\n", dict_get(dict, 69).option ? "SOME" : "NONE" , dict_get(dict, 69).val);
        printf("dict[361]:%s(%d)\n", dict_get(dict, 361).option ? "SOME" : "NONE" , dict_get(dict, 361).val);
    
        dict_free(&dict);

    } end_clock();

    printf("------cache test------\n");

    begin_clock("Cache Test"); {
        begin_clock("Fib without cache"); {
            printf("fib(40) = %d\n", fib(40));
        } end_clock();

        begin_clock("Fib with cache"); {
            printf("fib_cache(40) = %d\n", fib_cache(40));
            dict_print(__fib_cache);
        } end_clock();
    } end_clock();

    printf("\n");
    
    dump_summary(stdout);
    
    return 0;
}
#endif // DICT_DEBUG_MAIN
