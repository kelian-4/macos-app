// Notre serveur à la place de WindowServer. Première étape : enregistrer les services,
// journaliser chaque message et répondre « inconnu » pour que l’appelant ne bloque pas.
#include <mach/mach.h>
#include <mach/mig_errors.h>
#include <mach/ndr.h>
#include <servers/bootstrap.h>
#include <stdio.h>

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
