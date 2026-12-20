#pragma once

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define SEARCH_LIMIT 20

typedef struct {
    char* name;
    char* target;
    uint32_t popularity;
    unsigned match;
} SearchHit;

typedef struct {
    SearchHit hits[SEARCH_LIMIT];
    size_t count;
    size_t total;
} SearchResults;

static inline unsigned char search_fold(unsigned char c) {
    if(c >= 'A' && c <= 'Z') return c + ('a' - 'A');
    if(c == ' ' || c == '-' || c == '_' || c == '.') return 0;
    return c;
}

// Ordered letters also match, but contiguous names always outrank them.
static inline unsigned search_score(const char* query, const char* name) {
    while(*query && !search_fold(*query))
        query++;
    while(*name && !search_fold(*name))
        name++;
    if(!*query) return 0;
    unsigned best = 0;
    for(const char* start = name; *start; ++start) {
        if(search_fold(*start) != search_fold(*query)) continue;
        const char* q = query;
        const char* p = start;
        unsigned gaps = 0;
        while(*p && *q) {
            if(search_fold(*p) == search_fold(*q)) {
                do {
                    q++;
                } while(*q && !search_fold(*q));
            } else if(search_fold(*p)) {
                gaps++;
            }
            p++;
        }
        if(*q) continue;
        while(*p && !search_fold(*p))
            p++;
        if(!gaps && start == name) return *p ? 300 : 400;
        if(!gaps) return 200;
        unsigned score = gaps < 100 ? 100 - gaps : 1;
        if(score > best) best = score;
    }
    return best;
}

static inline void search_hit_free(SearchHit* hit) {
    free(hit->name);
    free(hit->target);
}

static inline void search_clear(SearchResults* results) {
    for(size_t i = 0; i < results->count; ++i)
        search_hit_free(&results->hits[i]);
    results->count = results->total = 0;
}

// Only retain the best matches, even on a card with hundreds of installed apps.
static inline void search_offer(
    SearchResults* results,
    const char* query,
    const char* name,
    const char* target,
    uint32_t popularity) {
    unsigned match = search_score(query, name);
    if(!match) return;
    results->total++;
    size_t pos = 0;
    while(pos < results->count) {
        SearchHit* old = &results->hits[pos];
        if(match != old->match) {
            if(match > old->match) break;
        } else if(popularity != old->popularity) {
            if(popularity > old->popularity) break;
        } else {
            int cmp = strcasecmp(name, old->name);
            if(cmp < 0 || (!cmp && strcmp(target, old->target) < 0)) break;
        }
        pos++;
    }
    if(pos == SEARCH_LIMIT) return;
    if(results->count == SEARCH_LIMIT) search_hit_free(&results->hits[--results->count]);
    SearchHit* hit = &results->hits[pos];
    memmove(hit + 1, hit, (results->count - pos) * sizeof(*hit));
    *hit = (SearchHit){strdup(name), strdup(target), popularity, match};
    results->count++;
}
