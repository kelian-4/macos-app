// Notre serveur à la place de WindowServer. Première étape : enregistrer les services,
// journaliser chaque message et répondre « inconnu » pour que l’appelant ne bloque pas.
#include <mach/mach.h>
#include <mach/mig_errors.h>
#include <mach/ndr.h>
#include <servers/bootstrap.h>
#include <stdio.h>
#include <string.h>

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

#pragma pack(push, 4)
typedef struct {
    mach_msg_header_t h;
    mach_msg_body_t corps;
    mach_msg_port_descriptor_t ports[2];
    unsigned char suite[12];
} reponse_deux_ports;

typedef struct {
    mach_msg_header_t h;
    mach_msg_body_t corps;
    mach_msg_ool_descriptor_t bloc;
    NDR_record_t ndr;
    unsigned compte;
} reponse_bloc;
#pragma pack(pop)

static void entete(mach_msg_header_t *r, const mach_msg_header_t *d, unsigned taille) {
    r->msgh_bits = MACH_MSGH_BITS(MACH_MSGH_BITS_REMOTE(d->msgh_bits), 0) | MACH_MSGH_BITS_COMPLEX;
    r->msgh_remote_port = d->msgh_remote_port;
    r->msgh_id = d->msgh_id + 100;
    r->msgh_size = taille;
}

static void envoyer(mach_msg_header_t *r) {
    kern_return_t e = mach_msg(r, MACH_SEND_MSG, r->msgh_size, 0, MACH_PORT_NULL, 0, MACH_PORT_NULL);
    if (e != 0) dprintf(2, "fenetres: envoi id=%d r=0x%x\n", r->msgh_id, e);
}

static void repondre_deux_ports(const mach_msg_header_t *d, mach_port_t a, mach_port_t b, unsigned taille) {
    reponse_deux_ports r = {0};
    entete(&r.h, d, taille);
    r.corps.msgh_descriptor_count = 2;
    mach_port_t p[2] = {a, b};
    for (int i = 0; i < 2; i++) {
        r.ports[i].name = p[i];
        r.ports[i].disposition = MACH_MSG_TYPE_COPY_SEND;
        r.ports[i].type = MACH_MSG_PORT_DESCRIPTOR;
    }
    memcpy(r.suite, &NDR_record, sizeof NDR_record);
    // 32000 : l’identifiant de connexion suit le NDR (octet 0x3c) et ne doit pas être nul.
    static unsigned prochaine_connexion = 0x1000;
    unsigned cid = ++prochaine_connexion;
    if (d->msgh_id == 32000) memcpy(r.suite + 8, &cid, sizeof cid);
    envoyer(&r.h);
}

// Droit d’envoi vers un port que nous servons.
static mach_port_t port_servi(mach_port_t lot) {
    mach_port_t p = nouveau_port(lot);
    mach_port_insert_right(mach_task_self(), p, p, MACH_MSG_TYPE_MAKE_SEND);
    return p;
}

// Zone de mémoire partagée, rendue sous forme de port d’entrée mémoire.
static mach_port_t memoire_partagee(vm_size_t taille) {
    vm_address_t zone = 0;
    memory_object_size_t n = taille;
    mach_port_t entree = MACH_PORT_NULL;
    kern_return_t a = vm_allocate(mach_task_self(), &zone, taille, VM_FLAGS_ANYWHERE);
    kern_return_t b = mach_make_memory_entry_64(mach_task_self(), &n, zone, VM_PROT_READ | VM_PROT_WRITE,
                                                &entree, MACH_PORT_NULL);
    dprintf(2, "fenetres: memoire partagee r=%d/%d port=0x%x\n", a, b, entree);
    return entree;
}

// État des écrans, format de docs/etat_ecrans.md : un écran, listes vides.
static size_t etat_un_ecran(unsigned char *t) {
    size_t n = 0;
#define U32(v) do { unsigned x = (v); memcpy(t + n, &x, 4); n += 4; } while (0)
    U32(1);                 // graine
    U32(0); U32(0);         // u64
    U32(0); U32(0); U32(0); U32(0); U32(1);
    U32(1);                 // nombre d’écrans
    U32(1);                 // premier champ de l’écran (supposé : identifiant)
    for (int i = 1; i < 15; i++) U32(0);
    memset(t + n, 0, 36); n += 36;
    U32(0); U32(0); U32(0); // le dernier : nombre de modes
    U32(0);                 // seconde liste
#undef U32
    return n;
}

static void repondre_bloc(const mach_msg_header_t *d) {
    static unsigned char etat[4096];
    reponse_bloc r = {0};
    entete(&r.h, d, sizeof r);
    r.corps.msgh_descriptor_count = 1;
    r.bloc.type = MACH_MSG_OOL_DESCRIPTOR;
    r.bloc.copy = MACH_MSG_VIRTUAL_COPY;
    r.bloc.address = etat;
    etat_un_ecran(etat);
    r.bloc.size = r.compte = sizeof etat;  // zéros au-delà : le désérialiseur lit plus loin
    r.ndr = NDR_record;
    envoyer(&r.h);
}

#pragma pack(push, 4)
typedef struct {
    mach_msg_header_t h;
    mach_msg_body_t corps;
    mach_msg_port_descriptor_t ports[3];
} reponse_trois_ports;
#pragma pack(pop)

// État des écrans : trois zones partagées, pour l’instant à zéro.
static void repondre_etat_ecrans(const mach_msg_header_t *d) {
    reponse_trois_ports r = {0};
    entete(&r.h, d, sizeof r);
    r.corps.msgh_descriptor_count = 3;
    for (int i = 0; i < 3; i++) {
        r.ports[i].name = memoire_partagee(1 << 20);
        r.ports[i].disposition = MACH_MSG_TYPE_COPY_SEND;
        r.ports[i].type = MACH_MSG_PORT_DESCRIPTOR;
    }
    envoyer(&r.h);
}

#pragma pack(push, 4)
// Réponse à _CASRegisterClient (40202), lue dans le stub de QuartzCore. Chaîne vide.
typedef struct {
    mach_msg_header_t h;
    mach_msg_body_t corps;
    mach_msg_port_descriptor_t ports[2];
    NDR_record_t ndr;
    unsigned a, b;
    unsigned chaine_debut, chaine_longueur;
    unsigned c;
} reponse_client_ca;
#pragma pack(pop)

static void repondre_client_ca(const mach_msg_header_t *d, mach_port_t lot) {
    reponse_client_ca r = {0};
    entete(&r.h, d, sizeof r);
    r.corps.msgh_descriptor_count = 2;
    for (int i = 0; i < 2; i++) {
        r.ports[i].name = port_servi(lot);
        r.ports[i].disposition = MACH_MSG_TYPE_COPY_SEND;
        r.ports[i].type = MACH_MSG_PORT_DESCRIPTOR;
    }
    r.ndr = NDR_record;
    r.a = r.b = 1;  // identifiant du client : rôle exact à confirmer
    envoyer(&r.h);
}

int main(void) {
    const char *noms[] = {"com.apple.windowserver", "com.apple.windowserver.active", "com.apple.CARenderServer"};
    mach_port_t lot = MACH_PORT_NULL;
    mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_PORT_SET, &lot);
    for (int i = 0; i < 3; i++) {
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
        if (in.h.msgh_id == 32006) {  // _CGSGetEventShmem
            repondre_deux_ports(&in.h, memoire_partagee(65536), memoire_partagee(65536), 52);
            continue;
        }
        if (in.h.msgh_id == 32000) {  // _SLSNewConnection
            // Premier port : mémoire de session (SLSPackagesSessionShmem), second : connexion.
            repondre_deux_ports(&in.h, memoire_partagee(1 << 20), port_servi(lot), 64);
            continue;
        }
        if (in.h.msgh_id == 34003) { repondre_bloc(&in.h); continue; }  // état des écrans
        if (in.h.msgh_id == 34006) { repondre_etat_ecrans(&in.h); continue; }  // initDisplayState
        if (in.h.msgh_id == 40202) { repondre_client_ca(&in.h, lot); continue; }  // _CASRegisterClient
        mig_reply_error_t rep = {0};
        rep.Head.msgh_bits = MACH_MSGH_BITS(MACH_MSGH_BITS_REMOTE(in.h.msgh_bits), 0);
        rep.Head.msgh_remote_port = in.h.msgh_remote_port;
        rep.Head.msgh_id = in.h.msgh_id + 100;
        rep.Head.msgh_size = sizeof rep;
        rep.NDR = NDR_record;
        // 30378 (_CGSSetProcessNotifyInterests) n’attend qu’un succès.
        rep.RetCode = in.h.msgh_id == 30378 ? KERN_SUCCESS : MIG_BAD_ID;
        mach_msg(&rep.Head, MACH_SEND_MSG, sizeof rep, 0, MACH_PORT_NULL, 0, MACH_PORT_NULL);
    }
}
