/* The layers of the skin of the people in Jason's Look and Lucia's Look (looks_skin.h), one line for each person, by the names in face_numbers.h: first the layers with their
   strength in percent, then tattoos and make-up. Read in the running game from the clothes of each person: what at least half of their outfits have, so
   dirt, blood and bruises of one scene stay out. For Mandy also the three lipsticks and shadows she changes between, for Andrea the make-up of ten of her 35 outfits.
   Not read in the game: Vicki (a public list; the strength of her one layer is not known). Kent Paul, Todd, Kirk and the Skunk Ape have no line.
   The first layer and the first two tattoos stand in face_numbers.h too. The game draws all tattoos here at 100 %; Lori's last one has 120 on her.
   The empty line after each list has to stay. */
#ifndef LEONIDA_SKIN_NUMBERS_H
#define LEONIDA_SKIN_NUMBERS_H

#define SKIN_JASON(X, L) \
    X("Cal", (L(0x7AAF93A3u, 65) L(0xE805B3B5u, 65) L(0xDBE4F07Eu, 65) L(0x4F88E921u, 30) L(0x3E864947u, 30) L(0x187E3975u, 30) L(0x7004B2F6u, 40) L(0x7D36BF2Du, 20) L(0x0C729411u, 20) L(0x43979AD4u, 20) L(0xF43C6DDEu, 100)), (L(0x6E5198B9u, 100) L(0x569A1E62u, 100) L(0xC9C18367u, 100))) \
    X("Brian", (L(0x24CEE6F6u, 58) L(0x27518A3Eu, 58) L(0x41682830u, 71) L(0x7C2A96A1u, 30) L(0x0ADBF959u, 30) L(0xA7700795u, 15) L(0x08EC2F31u, 80) L(0xD76DB572u, 50) L(0xD1C73821u, 50) L(0x59702E07u, 40) L(0xFB868AB3u, 20) L(0x9014EB45u, 20) L(0x6103BD36u, 10) L(0xD0AA4976u, 12) L(0xC9B26EEFu, 12) L(0x4DC32DB8u, 12) L(0x0998FA36u, 100) L(0x5EAAEB2Au, 70)), (L(0xE2ACC8B2u, 100) L(0x8B68C3E9u, 100))) \
    X("Raul", (L(0xC0850983u, 22) L(0xE56372E8u, 70) L(0x3F4A10C6u, 70) L(0xA1953525u, 60) L(0xED352E1Cu, 50) L(0x3D0DBA36u, 60) L(0x7021B9A5u, 60) L(0x85BFB4E1u, 100) L(0x6E8EF031u, 100)), ()) \
    X("Donnie", (L(0xFB868AB3u, 40) L(0x232E8B0Eu, 40) L(0x5922AD74u, 30) L(0x1195B2D3u, 30) L(0x0FD54FF1u, 30) L(0xF95E73ACu, 70) L(0x5C37CF6Au, 30) L(0xCB50DEE8u, 30) L(0xEB13A5D4u, 30) L(0xC207AF86u, 100)), (L(0xB8E2A549u, 100) L(0x731248A8u, 100) L(0xB0AFC425u, 100))) \
    X("Dre'Quan", (L(0xEC71AA47u, 80) L(0x8A2191D9u, 60) L(0x6E8EF031u, 60) L(0xA56043FDu, 35) L(0xD0AA4976u, 10) L(0x4DC32DB8u, 10)), (L(0x50121E2Bu, 100))) \
    X("Boobie", (L(0xD0AA4976u, 12) L(0x4DC32DB8u, 12) L(0xC9B26EEFu, 12) L(0xBA5FA76Du, 100) L(0x90910805u, 100) L(0x8A2191D9u, 100) L(0xA22C739Bu, 100) L(0x2AB50D84u, 100)), (L(0xB40595C4u, 100))) \
    X("Gallo", (L(0x9A8732A4u, 40) L(0x7D36BF2Du, 30) L(0xFB868AB3u, 30) L(0xF070FF24u, 5) L(0x5B9F8599u, 35) L(0x24076ECCu, 60) L(0x4CE16689u, 60) L(0xDFD43817u, 60) L(0x3D0DBA36u, 15) L(0x4AFAEF58u, 15)), ()) \
    X("Halifax", (L(0xA829F5B2u, 50) L(0xA43BDCABu, 50) L(0xD0AA4976u, 30) L(0x4DC32DB8u, 30) L(0xC9B26EEFu, 30) L(0x4AFAEF58u, 40) L(0xB41AECB6u, 40) L(0x827A4817u, 50) L(0xADD67646u, 60) L(0x0656BB29u, 30) L(0x56B04E12u, 100) L(0x7BF05D3Du, 100)), ()) \

#define SKIN_LUCIA(X, L) \
    X("Mandy", (L(0x98E8CD3Bu, 35) L(0x187E3975u, 16) L(0x3F4A10C6u, 40) L(0xE56372E8u, 40) L(0xB36C4263u, 40) L(0xF2B00C3Cu, 70) L(0x08D0F54Bu, 12) L(0x954D48DEu, 12) L(0xB726A702u, 12)), (L(0xEA860C74u, 100) L(0x6A5F9CBBu, 100) L(0xD3C4A91Du, 100) L(0x3DC3A07Fu, 100) L(0x0DA2F3A7u, 100))) \
    X("Vicki", (L(0x68C1525Du, 100)), (L(0x7A3293F8u, 100) L(0x8F9BE63Cu, 100) L(0xF2ABD72Bu, 100))) \
    X("Andrea", (), (L(0xFF3C56DAu, 100) L(0x929111A9u, 100) L(0x85863123u, 100))) \
    X("Roxy", (L(0x9F07C4C5u, 15) L(0x04EC2A6Au, 15) L(0x599FCDFAu, 15) L(0x8C64370Cu, 15) L(0x26E6B16Eu, 60) L(0x601353CBu, 25) L(0x844C4D58u, 25)), (L(0x1DCC76BEu, 100) L(0x6D85A81Bu, 100) L(0x94268C50u, 100) L(0xDB377E8Fu, 100))) \
    X("Bae-Luxe", (L(0x2F63F983u, 58) L(0xF95E73ACu, 80) L(0xB36C4263u, 25) L(0x0FD54FF1u, 80) L(0xE56372E8u, 25) L(0x1195B2D3u, 80) L(0xEAA65197u, 49) L(0x3F4A10C6u, 25)), (L(0xE8F6ACB1u, 100) L(0x61308565u, 100) L(0xB0786192u, 100))) \
    X("Shirley", (L(0x3F4A10C6u, 30) L(0xE56372E8u, 30) L(0xB36C4263u, 30) L(0xD1C73821u, 58) L(0xD76DB572u, 58) L(0x8291E0C5u, 58) L(0xDB4A87E6u, 58) L(0x3167B718u, 58) L(0xFB868AB3u, 58)), (L(0xBDA846CEu, 100) L(0x7DD1FC42u, 100))) \
    X("Lori", (L(0x0B3F2AB0u, 70) L(0x76091171u, 70) L(0xF7DB8D10u, 70) L(0x26A91E40u, 15) L(0x5C37CF6Au, 15) L(0xEB13A5D4u, 15) L(0xA93D38C9u, 60) L(0x03BF2766u, 60) L(0xC207AF86u, 35) L(0xB2727846u, 35)), (L(0x51CB864Bu, 100) L(0x5AC5DD21u, 100) L(0x86D093A3u, 120))) \
    X("Annabelle", (), (L(0xD4662AB5u, 100) L(0xF2ABD72Bu, 100))) \

#endif
