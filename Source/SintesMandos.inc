//  ============================================================================
//  COMO SE LLAMAN LOS CUATRO MANDOS DE CADA FORMA.
//
//  Estos nombres EXISTIAN y no se podian leer: estaban escritos en el
//  comentario de cada una de las dieciseis ramas de `rinde()` -«p1
//  desafinacion de la 2a sierra (cents), p2 cuanto abre el filtro la
//  envolvente, p3 resonancia, p4 sub seno»- o sea en el unico sitio donde la
//  cara no puede mirar. Aqui son la CLAVE de la tabla de idiomas, como los
//  `param[]` de un efecto.
//
//  Y el vocabulario se REPITE a proposito: RESO es el mismo mando en un bajo,
//  en un pluck y en un lead, AIRE lo mismo en un sub, en un coro y en una
//  flauta, y LENGUETA lo mismo en un acordeon y en un oboe -que es la misma
//  pieza de verdad-. Sesenta y pico palabras para noventa y seis huecos es lo
//  que hace que las veinticuatro se lean como una maquina y no como
//  veinticuatro.
//
//  El orden es el de `enum Forma`, y un `static_assert` lo vigila: una fila de
//  mas o de menos aqui pondria los nombres de una forma en la de al lado, que
//  es exactamente la clase de fallo que ninguna de las reglas del banco puede
//  ver -un mando bien maquetado con el rotulo de otro-. Las ocho ultimas van al
//  final por lo mismo que en la tabla: el orden ES la identidad.
//  ============================================================================
static const char* const kMandosDeForma[kFamilias][4] =
{
    /* fBajo     */ { "DESAFINE|ins", "FILTRO|ins",  "RESO|ins",      "SUB|ins"       },
    /* fSub      */ { "ARMONICO|ins", "SATURA|ins",  "CAIDA TONO|ins","AIRE|ins"      },
    /* fEp       */ { "MARTILLO|ins",   "SATURA|ins",     "LESLIE|ins",     "DISPERSA|ins"  },
    /* fOrgano   */ { "PERCU|ins",      "LESLIE|ins",     "SATURA|ins",     "DISPERSA|ins"  },
    /* fCuerdas  */ { "DISPERSA|ins",   "VIBRATO|ins",    "ARCO|ins",       "SALA|ins"      },
    /* fColchon  */ { "DISPERSA|ins",   "BARRIDO|ins",    "PASO ALTO|ins",  "SALA|ins"      },
    /* fPluck    */ { "FORMA|ins",    "CAIDA|ins",   "RESO|ins",      "CUERPO|ins"    },
    /* fCampana  */ { "GOLPE|ins",      "CUERPO|ins",     "GEMELA|ins",     "SALA|ins"      },
    /* fMetales  */ { "SOPLO|ins",      "SATURA|ins",     "DISPERSA|ins",   "SALA|ins"      },
    /* fLead     */ { "ANCHO|ins",    "MODULA|ins",  "RESO|ins",      "SUB|ins"       },
    /* fCoro     */ { "VOCAL|ins",      "AIRE|ins",       "DISPERSA|ins",   "SALA|ins"      },
    /* fGuitarra */ { "PULSO|ins",      "CUERPO|ins",     "SATURA|ins",     "MUERTE|ins"    },
    /* fMazo     */ { "GOLPE|ins",      "CUERPO|ins",     "MODULA|ins",     "SALA|ins"      },
    /* fClav     */ { "CENTRO|ins",     "Q|ins",          "SATURA|ins",     "MUERTE|ins"    },
    /* fFlauta   */ { "AIRE|ins",       "VIBRATO|ins",    "ENTRADA|ins",    "SALA|ins"      },
    /* fArpa     */ { "DEDO|ins",       "CUERPO|ins",     "GEMELA|ins",     "SALA|ins"      },
    /* fFm       */ { "RAZON A|ins",  "INDICE|ins",  "RAZON B|ins",   "REALIMENTA|ins"},
    /* fSync     */ { "RAZON|ins",    "BARRIDO|ins", "VENTANA|ins",   "SUB|ins"       },
    /* fPiano    */ { "MARTILLO|ins",   "CAJA|ins",       "GEMELA|ins",     "SALA|ins"      },
    /* fAcordeon */ { "MUSETTE|ins",    "LENGUETA|ins",   "FUELLE|ins",     "SALA|ins"      },
    /* fSitar    */ { "ZUMBIDO|ins",    "SIMPATICAS|ins", "DRON|ins",       "SALA|ins"      },
    /* fCello    */ { "ARCO|ins",       "CUERPO|ins",     "VIBRATO|ins",    "SALA|ins"      },
    /* fCana     */ { "TUBO|ins",       "ALIENTO|ins",    "LENGUETA|ins",   "SALA|ins"      },
    /* fTubo     */ { "OCTAVA|ins",     "CHIFF|ins",      "VIENTO|ins",     "SALA|ins"      },
};

//  Y LOS OCHO DE ATRAS, que son los mismos en las veinticuatro: es lo que los
//  separa de los de forma y por lo que su rango sale de las 384 y no de las 16.
//
//  Eran CUATRO. Los otros cuatro son la envolvente que faltaba y la respuesta
//  al toque: sin SOSTEN y CAE EN la nota se quedaba clavada a tope mientras la
//  aguantas -ataque y nada mas-, sin SENS los 384 respondian al toque con la
//  misma ley clavada, y sin ESCALA la nota aguda tardaba en apagarse lo mismo
//  que la grave, que es lo que delata a un sampler.
static const char* const kMandosComunes[8] =
    { "ATAQUE|ins", "CAIDA ENV|ins", "SUELTA|ins",  "BRILLO|ins",
      "SOSTEN|ins", "CAE EN|ins",    "SENS|ins",    "ESCALA|ins" };
