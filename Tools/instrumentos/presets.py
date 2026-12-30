"""Los 16 presets de cada familia grabada: nombre, tono, los cuatro mandos de su familia (0 a 1), brillo y lo que cambie.
Lo que no se dice aqui -ataque, caida, suelta y los cuatro de tocar- se queda en lo que la tabla ya tenia."""
P={
'PIANOS':[  # MARTILLO CAJA GEMELA SALA
('GRAND','gran',.30,.42,0,.25,.98),('UPRIGHT','vert',.35,.62,0,.15,1.25),('BRIGHT P','gran',.60,.10,0,.18,3.3),('MELLOW P','gran',.15,.58,0,.30,.62),
('HONKY','honk',.45,.35,.75,.15,1.5),('STUDIO','gran',.75,.10,0,.02,1.62),('JAZZ P','vert',.10,.30,.12,.45,.50),('ROCK P','vert',.80,.60,.15,.12,3.6),
('SOFT P','gran',0,.50,.10,.45,.42),('HARD P','gran',1,.95,0,.10,5.0),('OLD','honk',.30,.75,.50,.08,.60),('TACK','honk',.95,.05,.35,.10,3.6),
('WARM P','vert',.20,1,.10,.28,.52),('CLOSE','vert',.60,0,0,0,2.1),('HALL P','gran',.30,.40,0,1,1.0),('DARK P','vert',0,1,0,.60,.32)],
'PIANO ELEC':[  # MARTILLO SATURA LESLIE DISPERSA
('TINE','lami',.40,.10,0,.20,1.25),('TREM EP','lami',.30,.28,.50,.10,.95),('REED EP','leng',.40,.35,.40,0,1.7),('DIGITAL','fmel',.40,0,0,.35,1.3),
('BELL EP','fmbr',.45,0,.15,.50,1.2),('SOFT EP','lami',0,0,.30,.40,.58),('BARK','leng',.70,.85,0,0,1.9),('VINTAGE','leng',.20,.60,.80,.10,.62),
('PHASE EP','lami',.35,.10,.20,1,.85),('HARD EP','lami',1,.90,0,0,2.3),('MELLOW','leng',0,.10,.20,.30,.48),('GLASS','fmel',.10,0,.30,.80,4.0),
('CLICK EP','leng',1,.40,0,.10,3.2),('DARK EP','lami',.10,.55,.60,.20,.36),('WIDE','fmel',.30,.25,.90,1,.80),('CHIME EP','fmbr',1,.10,.60,.70,4.0)],
'ORGANOS':[  # PERCU LESLIE SATURA DISPERSA
('DRAWBAR','draw',0,.35,.15,0,1.2),('JAZZ','perc',.50,.20,.10,0,.78),('GOSPEL','draw',.35,.80,.40,.10,1.5),('ROCK ORG','rock',0,.60,.80,0,1.5),
('FULL','draw',0,.50,.30,.55,2.1),('PERC ORG','perc',1,.10,0,0,1.2),('REED','rock',.20,0,.50,.35,2.3),('FLUTE ORG','draw',0,.10,0,.20,.42),
('TREMOLO','draw',.10,1,.10,.30,.90),('CHURCH','tubo',0,0,0,.70,1.0),('BEAT ORG','rock',.50,.30,.30,.60,3.4),('COMBO ORG','perc',.70,.50,.55,.80,2.7),
('BASS ORG','draw',0,.15,.45,0,.30),('BRIGHT','rock',0,.15,.10,.10,3.0),('SOFT ORG','perc',.10,.30,0,.90,.40),('THIRD','draw',.85,.60,1,.40,2.6)],
'CUERDAS':[  # DISPERSA VIBRATO ARCO SALA
('ENSEMBLE','orqu',.25,.10,.35,.35,1.1),('VIOLINS','viol',0,.40,.50,.30,1.5),('VIOLA','vila',.45,.30,.20,.65,.78),('CELLO ENS','chel',.30,.10,.40,.40,.85),
('CINEMA','orqu',.60,.10,.70,.85,2.5),('TREMOLO ST','viol',.20,1,.60,.40,.85),('LUSH','sint',.70,.10,.20,.60,.95),('MARCATO','orqu',.10,0,1,.25,2.8),
('SLOW STR','orqu',.40,.15,0,.60,.62),('HALL','viol',.30,.10,.30,1,.85),('ANALOG ST','sint',.30,0,.35,.10,1.9),('THIN','viol',0,.20,.60,0,2.7),
('WARM ST','vila',.50,.10,.20,.50,.50),('VIBRATO','orqu',.05,.78,.40,.10,1.9),('SUL PONT','orqu',.55,.05,1,.60,5.0),('WIDE ST','sint',1,.30,.30,.45,1.4)],
'CELLOS':[  # ARCO CUERPO VIBRATO SALA
('CELLO','chel',.30,.50,.10,.32,.95),('VIOLA S','vila',.35,.28,.30,.25,1.5),('BASS BOW','cont',.35,.50,0,.30,.90),('SOLO','chel',.55,.18,.50,.20,1.9),
('PRESSED','chel',1,.95,.05,0,3.4),('LIGHT','vila',.10,.15,.15,.50,.85),('PONT SOLO','chel',.80,0,.20,.30,5.0),('SUL TAST','chel',0,.30,.20,.50,.45),
('VIB SOLO','cont',.45,.20,1,.35,1.9),('FLAT','cont',.30,.25,0,.10,1.6),('ROSIN','vila',1,.40,.20,.10,2.8),('WARM C','chel',.20,.85,.20,.40,.60),
('EDGY','cont',.90,.15,.20,.15,3.0),('HALL C','chel',.20,.40,.10,1,.92),('CLOSE C','vila',.60,.75,0,0,1.05),('DARK C','cont',.10,1,.20,.50,.36)],
'METALES':[  # SOPLO SATURA DISPERSA SALA
('BRASS','secc',.10,.20,.10,.25,1.2),('TRUMPET','trom',.10,.10,0,.25,1.4),('HORN','hoor',.10,0,0,.45,.90),('SECTION','secc',.10,.40,.45,.40,1.9),
('SYNTH BR','mets',0,.20,.30,.10,1.9),('TROMBONE','tbon',.15,.10,0,.20,1.0),('FANFARE','trom',.10,.55,.55,.60,2.0),('SOFT BR','hoor',.20,0,.30,.60,.50),
('STAB BR','mets',0,.75,0,.05,3.0),('MUTED BR','trom',.40,.60,0,.10,.58),('BIG BAND','secc',.20,.65,.20,.15,2.8),('TUBA','tbon',.30,0,0,.15,.40),
('SWELL','hoor',.10,.25,.60,.80,1.5),('BRIGHT BR','trom',0,.30,.10,.10,3.6),('WIDE BR','mets',0,.10,1,.40,1.0),('GROWL BR','tbon',1,1,.10,.10,2.4)],
'VIENTOS':[  # AIRE VIBRATO ENTRADA SALA
('FLUTE','flau',.20,.20,.10,.30,1.2),('PAN','cali',.50,0,.70,.35,1.0),('RECORDER','reco',.10,.10,.20,.20,1.3),('OCARINA','ocar',.05,.15,.10,.30,1.0),
('BREATH','flau',1,.10,.30,.30,1.6),('WHISTLE','ocar',.10,.60,0,.25,2.8),('SHAKU','beix',.55,.70,.80,.50,.90),('LOW FLUTE','flau',.35,.15,.10,.35,.42),
('PICCOLO','reco',0,.30,.40,.30,3.4),('BAMBOO','beix',.20,.20,.30,.20,1.7),('SOFT WND','ocar',.30,.05,0,.60,.50),('AIRY','cali',1,.20,.10,.70,2.4),
('OVERBLOW','reco',.75,.50,1,.10,2.2),('CLARINET','clar',.05,.10,.10,.20,1.0),('OBOE','oboe',.05,.30,.10,.25,1.4),('CALLIOPE','cali',.10,.65,0,0,1.5)],
'CANAS':[  # TUBO ALIENTO LENGUETA SALA
('BASS CLAR','clar',1,.10,.25,.20,.70),('OBOE DAM','oboe',.85,.15,.15,.40,.75),('BASSOON','fago',.40,.10,.35,.25,1.1),('SAX','saxo',.40,.20,.35,.20,1.3),
('REEDY C','oboe',.20,.05,.95,.10,2.8),('HOLLOW C','clar',.30,.15,0,.40,1.2),('BREATHY','saxo',.55,1,.20,.30,1.1),('TIGHT','oboe',0,0,.60,.05,1.6),
('OPEN C','clar',.40,.05,.65,.25,2.4),('SOFT C','saxo',.65,.35,.10,.60,.50),('NASAL','gait',.10,0,.35,.20,1.0),('LOW REED','fago',.90,.20,.10,.30,.55),
('HIGH REED','saxo',0,.10,.85,.15,3.8),('DOUBLE R','fago',.25,.30,.85,.15,2.4),('SHAWM','gait',.50,.10,1,.50,2.8),('CHALUM','clar',.45,.35,.20,.50,.46)],
'TUBOS':[  # OCTAVA CHIFF VIENTO SALA
('BOURDON','tubo',0,.30,.10,.40,.60),('PRINCIPAL','tubo',.20,.20,.10,.50,1.3),('FLUTE 8','cali',0,.40,.10,.40,.90),('NAZARD','tubo',.60,.30,.15,.30,.64),
('MIXTURE','tubo',1,.20,.10,.40,3.6),('GEDACKT','flau',0,.10,0,.20,.50),('CHIFFY','cali',.30,1,.10,.25,1.7),('SMOOTH','tubo',0,0,0,.70,.55),
('PLENUM','tubo',1,.10,.20,.90,1.4),('SOFT PIPE','cali',.10,.20,.30,.80,.65),('CATHEDRAL','tubo',.25,.10,.10,1,1.2),('POSITIV','reco',.60,.50,0,.15,2.4),
('PEDAL','tubo',0,.15,.10,.50,.22),('TIERCE','cali',.80,.30,.20,.35,2.8),('CORNET','tubo',.70,.40,.90,.30,1.3),('REGAL','gait',.90,.20,.60,.10,2.6)],
'COLCHONES':[  # DISPERSA BARRIDO PASO ALTO SALA
('PWM PAD','sint',.50,.30,0,.30,1.1),('SWEEP','barr',.30,1,0,.40,1.5),('GLASS PAD','frot',.30,.10,.40,.50,2.6),('DARK PAD','cine',.40,.20,0,.50,.42),
('AIR','corp',.50,.10,.85,.60,3.2),('VOICES','corp',.40,.15,.10,.50,1.0),('MOTION','cine',.60,.90,.20,.35,1.6),('SOFT PAD','nuev',.20,0,0,.40,.55),
('HUGE','cine',1,.30,0,1,1.0),('THIN PAD','frot',.10,.30,1,.20,1.8),('POLY PAD','barr',.70,.10,0,.15,1.2),('DRIFT','nuev',.90,.55,.10,.70,1.1),
('BREATH PD','corp',.80,.50,.55,.30,1.5),('CRYSTAL','nuev',.40,.20,.75,.80,4.0),('LOW PAD','barr',.30,.20,0,.30,.34),('EVOLVE','frot',.70,.80,.20,.90,1.0)],
'COROS':[  # VOCAL AIRE DISPERSA SALA
('AAH','voca',0,.10,.20,.40,1.25),('OOH','vocu',.55,.10,.20,.45,.95),('MIXED','voca',.40,.15,.50,.50,1.3),('BOYS','voce',.20,.10,.10,.60,1.9),
('SOPRANO','voca',.10,.20,.10,.55,2.6),('BASS CH','vocu',.30,.05,.20,.50,.27),('SYN VOX','corp',.50,0,.60,.20,1.5),('WHISPER','voce',.50,1,.30,.40,2.0),
('GREGOR','vocu',.40,.05,.05,.85,.65),('VOWEL A','voca',.25,0,0,.12,.80),('VOWEL E','voce',.10,0,0,.20,1.1),('VOWEL I','voce',1,0,0,.20,1.7),
('VOWEL O','voca',.75,0,0,.20,.75),('VOWEL U','vocu',1,0,0,.20,.46),('WIDE CH','corp',.15,.25,1,.60,1.0),('DARK CH','voca',.90,.10,.40,.80,.36)],
'CUERDA PULS':[  # PULSO CUERPO SATURA MUERTE
('NYLON','nylo',0,.40,0,0,1.2),('STEEL GT','acer',0,.35,0,0,1.4),('ELECTRIC','elec',.20,.35,.30,0,1.2),('MUTED GT','elec',.30,.40,.20,.75,1.0),
('JAZZ GT','elec',.60,.75,.05,.10,.50),('FOLK GT','acer',.25,.10,.10,0,2.4),('BASS GT','bajo',0,.50,.10,0,.90),('REQUINTO','ukel',.50,.95,0,0,.65),
('BANJO','ukel',.15,0,.15,.45,3.0),('DRIVE GT','elec',.10,.30,1,0,1.6),('UKULELE','ukel',0,.40,0,0,1.2),('CLEAN GT','elec',0,.25,0,0,2.1),
('WARM GT','nylo',.50,.95,0,.05,.52),('BRIGHT GT','acer',.85,0,.20,0,3.4),('PICK','puab',.30,.30,.20,.15,2.2),('THUMB','bajo',.50,1,.30,.55,.50)],
'ARPAS':[  # DEDO CUERPO GEMELA SALA
('HARP','arpa',.35,.40,0,.30,1.2),('CONCERT','arpa',.30,.55,.10,.75,.85),('SMALL HP','arpa',.70,0,0,.08,3.2),('GLISS','arpa',.20,.30,.45,.60,2.0),
('KOTO','koto',.40,.40,0,.20,1.3),('ZITHER','cita',.35,.40,0,.20,1.2),('AUTOHARP','cita',.65,.25,.65,.25,1.9),('SOFT HP','arpa',0,.50,.20,.40,.32),
('BRIGHT HP','khim',.50,.15,0,.20,2.2),('DEEP HP','koto',.10,1,.10,.40,.50),('METAL HP','khim',1,.05,.30,.30,3.6),('PIZZICATO','pizz',.35,.40,0,.30,1.2),
('LONG HP','cita',.10,.55,.30,1,.70),('SHORT HP','koto',.90,.15,0,.05,2.6),('WIDE HP','arpa',.45,.50,1,.60,.70),('GLASS HP','khim',.20,.30,.80,.85,1.0)],
'MAZOS':[  # GOLPE CUERPO MODULA SALA
('MARIMBA','mari',.35,.40,0,.30,1.2),('VIBES','vibr',.30,.40,.75,.40,1.1),('XYLO','xilo',.40,.35,0,.20,1.5),('KALIMBA','kali',.35,.40,0,.25,1.2),
('BALAFON','mari',.75,.60,0,.10,2.0),('WOOD BL','mari',1,0,0,.10,3.4),('STEEL DR','hang',.75,.10,.20,.15,3.8),('TOY','gloc',.45,.20,0,.10,1.3),
('SOFT MAL','vibr',0,.55,0,.60,.45),('HARD MAL','mari',.95,.10,0,.45,3.0),('BASS MAR','mari',.20,1,0,.35,.45),('GLASS MAL','vaso',.35,.30,0,.50,1.6),
('LOG','xilo',.60,.95,0,.15,.55),('CLAVE','xilo',.90,0,0,0,3.8),('HANDPAN','hang',.20,.60,0,.50,.75),('DULCIMER','khim',.70,.60,0,.10,1.05)],
'CAMPANAS':[  # GOLPE CUERPO GEMELA SALA
('BELL','tubu',.60,.20,0,.35,2.4),('TUBULAR','tubu',.30,.45,0,.50,.95),('GLOCK','gloc',.35,.40,0,.30,1.3),('GAMELAN','hang',.90,.05,1,.45,1.5),
('CHIME','cris',.50,.30,.20,.50,1.6),('MUSIC BOX','gloc',.60,.20,0,.10,.70),('GONG','tubu',0,1,.50,.70,.40),('CROTALE','gloc',.95,0,.30,.55,3.2),
('SOFT BELL','vaso',.10,.45,.20,.50,.58),('METAL','cris',1,.05,.60,.20,3.0),('TEMPLE','hang',.10,.85,.10,.90,.60),('STEEL','vibr',1,0,.30,.20,4.2),
('ICE','vaso',.60,0,.90,.80,3.2),('CHURCH BL','tubu',.70,.65,.25,1,.72),('HAND BELL','gloc',.15,.70,0,.75,.62),('DREAM','cris',.10,.55,1,.90,.80)],
'ACORDEON':[  # MUSETTE LENGUETA FUELLE SALA
('MUSETTE','acor',.55,.40,.15,.25,1.5),('DRY','arin',0,.30,.05,.10,1.0),('BANDONEON','band',.10,.40,.20,.30,1.3),('TANGO','band',.20,.75,.35,.45,1.7),
('FOLK','acor',.30,.05,.40,.15,1.0),('WET','acor',1,.25,.20,.60,.62),('BASSETTI','arin',.15,.10,.30,.45,.45),('CLARIN','arin',.10,.90,.10,.20,3.0),
('MASTER','band',.60,.35,.10,.20,3.6),('VIOLIN AC','acor',.40,.55,.60,.35,2.8),('SWEET','arin',.60,.20,.25,.55,.80),('HARSH AC','acor',.20,1,0,.05,3.6),
('SMALL','arin',.20,.65,1,.10,1.9),('FULL ACC','band',.90,.20,.25,.50,.72),('REEDY','acor',0,.85,.05,0,1.3),('OLD AC','band',.45,0,.80,.15,.48)],
'SITAR':[  # ZUMBIDO SIMPATICAS DRON SALA
('SITAR','sita',.30,.35,0,.20,1.3),('JAWARI','sita',1,.20,0,.15,2.0),('TAMBURA','tamp',.20,.70,.30,.40,.90),('RAGA','sita',.55,.60,.40,.35,1.1),
('BUZZ S','sita',1,0,0,.05,1.0),('CLEAN S','sita',0,.25,0,.25,.95),('DEEP S','sita',.15,.55,.55,.30,.50),('HIGH S','sita',.30,.05,0,.10,4.4),
('SHORT SIT','sita',.20,0,0,0,1.5),('LONG','tamp',.10,1,0,.60,1.1),('DRONE','tamp',.05,.80,1,.50,.55),('PLUCK S','tamp',.60,.10,0,.05,2.6),
('SOFT SI','sita',0,.50,.10,.70,.42),('OPEN','tamp',.35,.60,.15,.30,1.7),('MUTED SIT','tamp',.10,0,.20,.05,.80),('TAMPURA','tamp',1,.90,.55,.80,1.5)],
'CLAVES':[  # CENTRO Q SATURA MUERTE
('CLAV','clav',.40,.30,.10,.10,1.2),('FUNK CLV','clav',.60,.65,.40,.45,1.9),('HARPSI','clvc',.50,.10,0,0,1.3),('MUTE CLV','clav',.30,.30,.10,.90,.90),
('BRIGHT CV','clav',.90,.30,.15,.10,3.6),('WAH CLV','clav',.45,1,.30,.15,1.2),('BASS CLV','clav',0,.50,.30,.20,.46),('THIN CLV','clvc',1,.65,0,.30,3.0),
('SOFT CLV','clvc',.10,.30,0,.20,.40),('METAL CLV','clvc',.80,1,.35,.20,3.2),('PHASE CLV','clav',.15,.85,.60,0,1.4),('DIRT CLV','clav',.50,.30,1,.15,2.2),
('LUTE STOP','clvc',.20,.20,0,.80,.90),('SHORT CLV','clvc',.60,.20,.10,1,2.2),('LONG CLV','clvc',.30,0,.20,0,.80),('RES CLV','clav',1,1,.50,.30,2.0)],
}
SUELTOS={('BAJOS','LADDER'):'bsin',('BAJOS','FM BS'):'late',('BAJOS','RUBBER'):'bfme'}   # aqui los mandos son los de la familia sintetizada
