// Pure host-testable roster table operations. No ESP/FreeRTOS deps — mirrors
// TaipanMiner's components/knot/src/knot_table.c, narrowed to brood_peer_t's
// fields (board/version/state; no worker/ui — brood has no such concept).

#include <string.h>

#include "brood.h"

int brood_roster_upsert(brood_peer_t *table, size_t cap, const brood_peer_t *peer)
{
    if (!table || !peer || !peer->id.instance_name[0]) {
        return -1;
    }

    // First pass: evict stale entries with the same hostname but a different
    // instance_name (e.g. after an OTA the device re-announces under a new
    // instance label while IDF's mdns cache still holds the old one).
    if (peer->id.hostname[0]) {
        for (size_t i = 0; i < cap; i++) {
            if (table[i].id.instance_name[0] != '\0' &&
                strcmp(table[i].id.instance_name, peer->id.instance_name) != 0 &&
                strcmp(table[i].id.hostname, peer->id.hostname) == 0) {
                table[i].id.instance_name[0] = '\0';
            }
        }
    }

    // Second pass: upsert by instance_name; track first empty slot for insert.
    int empty_slot = -1;
    for (size_t i = 0; i < cap; i++) {
        if (table[i].id.instance_name[0] == '\0') {
            if (empty_slot == -1) {
                empty_slot = (int)i;
            }
        } else if (strcmp(table[i].id.instance_name, peer->id.instance_name) == 0) {
            table[i] = *peer;
            return (int)i;
        }
    }

    if (empty_slot != -1) {
        table[empty_slot] = *peer;
        return empty_slot;
    }

    return -1;
}

int brood_roster_remove(brood_peer_t *table, size_t cap, const char *instance_name)
{
    if (!table || !instance_name || !instance_name[0]) {
        return -1;
    }

    for (size_t i = 0; i < cap; i++) {
        if (table[i].id.instance_name[0] != '\0' &&
            strcmp(table[i].id.instance_name, instance_name) == 0) {
            table[i].id.instance_name[0] = '\0';
            return (int)i;
        }
    }

    return -1;
}

size_t brood_roster_snapshot_table(const brood_peer_t *table, size_t cap,
                                   brood_peer_t *out, size_t out_cap)
{
    if (!table || !out) {
        return 0;
    }

    size_t copied = 0;
    for (size_t i = 0; i < cap && copied < out_cap; i++) {
        if (table[i].id.instance_name[0] != '\0') {
            out[copied] = table[i];
            copied++;
        }
    }

    return copied;
}

void brood_roster_apply_txt(brood_peer_t *peer, const bb_mdns_txt_t *txt, size_t txt_count)
{
    if (!peer || !txt) {
        return;
    }

    for (size_t i = 0; i < txt_count; i++) {
        if (!txt[i].key || !txt[i].value) {
            continue;
        }

        if (strcmp(txt[i].key, "board") == 0) {
            strncpy(peer->board, txt[i].value, sizeof(peer->board) - 1);
            peer->board[sizeof(peer->board) - 1] = '\0';
        } else if (strcmp(txt[i].key, "version") == 0) {
            strncpy(peer->version, txt[i].value, sizeof(peer->version) - 1);
            peer->version[sizeof(peer->version) - 1] = '\0';
        } else if (strcmp(txt[i].key, "state") == 0) {
            strncpy(peer->state, txt[i].value, sizeof(peer->state) - 1);
            peer->state[sizeof(peer->state) - 1] = '\0';
        }
    }
}
