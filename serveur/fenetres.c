// Notre serveur à la place de WindowServer. Première étape : enregistrer les services,
// journaliser chaque message et répondre « inconnu » pour que l’appelant ne bloque pas.
#include <mach/mach.h>
#include <mach/mig_errors.h>
#include <mach/ndr.h>
#include <servers/bootstrap.h>
#include <stdio.h>

// Réponses lues dans les stubs MIG de SkyLight (macOS 26.7.3).
#pragma pack(push, 4)
typedef struct {
    mach_msg_header_t h;
    mach_msg_body_t corps;
    mach_msg_port_descriptor_t port;
    // Suite propre à la réponse de connexion (29000).
    NDR_record_t ndr;
    int version, revision;
    unsigned char sans_controle, marge[3];
} reponse_port;
#pragma pack(pop)

// Nouveau port que nous servons, ajouté à l’ensemble écouté.
static mach_port_t nouveau_port(mach_port_t lot) {
    mach_port_t p = MACH_PORT_NULL;
    mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &p);
    mach_port_move_member(mach_task_self(), p, lot);
    return p;
}

static void repondre_port(const mach_msg_header_t *d, mach_port_t lot, unsigned taille) {
    reponse_port r = {0};
    r.h.msgh_bits = MACH_MSGH_BITS(MACH_MSGH_BITS_REMOTE(d->msgh_bits), 0) | MACH_MSGH_BITS_COMPLEX;
    r.h.msgh_remote_port = d->msgh_remote_port;
    r.h.msgh_id = d->msgh_id + 100;
    r.h.msgh_size = taille;
    r.corps.msgh_descriptor_count = 1;
    r.port.name = nouveau_port(lot);
    r.port.disposition = MACH_MSG_TYPE_MAKE_SEND;
    r.port.type = MACH_MSG_PORT_DESCRIPTOR;
    r.ndr = NDR_record;
    r.version = 600;
    mach_msg(&r.h, MACH_SEND_MSG, taille, 0, MACH_PORT_NULL, 0, MACH_PORT_NULL);
}

int main(void) {
    const char *noms[] = {"com.apple.windowserver", "com.apple.windowserver.active"};
    mach_port_t lot = MACH_PORT_NULL;
    mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_PORT_SET, &lot);
    for (int i = 0; i < 2; i++) {
        mach_port_t p = MACH_PORT_NULL;
        kern_return_t r = bootstrap_check_in(bootstrap_port, noms[i], &p);
        dprintf(2, "fenetres: %s enregistre r=%d port=0x%x\n", noms[i], r, p);
        if (r == 0) mach_port_move_member(mach_task_self(), p, lot);
    }
    static union { mach_msg_header_t h; char o[65536]; } in;
    for (;;) {
        kern_return_t r = mach_msg(&in.h, MACH_RCV_MSG, 0, sizeof in, lot, 0, MACH_PORT_NULL);
        if (r != 0) { dprintf(2, "fenetres: reception r=0x%x\n", r); return 1; }
        dprintf(2, "fenetres: message id=%d taille=%u bits=0x%x\n", in.h.msgh_id, in.h.msgh_size, in.h.msgh_bits);
        if (in.h.msgh_remote_port == MACH_PORT_NULL) { mach_msg_destroy(&in.h); continue; }
        if (in.h.msgh_id == 29010) { repondre_port(&in.h, lot, 40); continue; }  // _get_session_port
        if (in.h.msgh_id == 29000) { repondre_port(&in.h, lot, 60); continue; }  // _connect_and_check
        mig_reply_error_t rep = {0};
        rep.Head.msgh_bits = MACH_MSGH_BITS(MACH_MSGH_BITS_REMOTE(in.h.msgh_bits), 0);
        rep.Head.msgh_remote_port = in.h.msgh_remote_port;
        rep.Head.msgh_id = in.h.msgh_id + 100;
        rep.Head.msgh_size = sizeof rep;
        rep.NDR = NDR_record;
        rep.RetCode = MIG_BAD_ID;
        mach_msg(&rep.Head, MACH_SEND_MSG, sizeof rep, 0, MACH_PORT_NULL, 0, MACH_PORT_NULL);
    }
}
