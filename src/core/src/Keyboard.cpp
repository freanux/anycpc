#include "Keyboard.hpp"

Keyboard::Keyboard(Type type) : type(type), scanline(0) {
    reset();
    map_autotype();
}

void Keyboard::reset() {
    scanline = 0;
    reset_matrix();
}

void Keyboard::reset_matrix() {
    for (int i = 0; i < 16; i++) {
        matrix[i] = 0xff;
    }
}

void Keyboard::set_keyboard_type(Type type) {
    this->type = type;
    map_autotype();
}

Keyboard::Type Keyboard::get_keyboard_type() const {
    return type;
}

void Keyboard::map_autotype() {
    for (int i = 0; i < 256; i++) {
        atkeys[i].key = 0xff;
        atkeys[i].alt_key = 0xff;
    }

    if (type == TypeAZERTY) {
        atkeys[10].key = 34;           //enter
        atkeys[27].key = 130;          //esc
        atkeys[32].key = 87;           //space

        atkeys[33].key = 80;           //!
        atkeys[34].key = 113;          //"
        atkeys[35].key = 35;           //#
        atkeys[36].key = 38;           //$
        atkeys[37].alt_key = 37;
        atkeys[37].key = 52;           //%
        atkeys[38].key = 128;          //&
        atkeys[39].key = 112;          //'
        atkeys[40].key = 97;           //(
        atkeys[41].key = 49;           //)
        atkeys[42].key = 33;           //*
        atkeys[43].alt_key = 37;
        atkeys[43].key = 54;           //+

        atkeys[44].key = 70;           //,
        atkeys[45].key = 48;           //-
        atkeys[46].alt_key = 37;
        atkeys[46].key = 71;           //.
        atkeys[47].alt_key = 37;
        atkeys[47].key = 55;           ///

        atkeys[48].alt_key = 37;
        atkeys[48].key = 64;           //0
        atkeys[49].alt_key = 37;
        atkeys[49].key = 128;          //1
        atkeys[50].alt_key = 37;
        atkeys[50].key = 129;          //2
        atkeys[51].alt_key = 37;
        atkeys[51].key = 113;          //3
        atkeys[52].alt_key = 37;
        atkeys[52].key = 112;          //4
        atkeys[53].alt_key = 37;
        atkeys[53].key = 97;           //5
        atkeys[54].alt_key = 37;
        atkeys[54].key = 96;           //6
        atkeys[55].alt_key = 37;
        atkeys[55].key = 81;           //7
        atkeys[56].alt_key = 37;
        atkeys[56].key = 80;           //8
        atkeys[57].alt_key = 37;
        atkeys[57].key = 65;           //9

        atkeys[58].key = 55;           //:
        atkeys[59].key = 71;           //;

        atkeys[60].alt_key = 37;
        atkeys[60].key = 33;           //<
        //atkeys[61].alt_key = 37;
        atkeys[61].key = 54;           //=
        atkeys[62].alt_key = 37;
        atkeys[62].key = 35;           //>

        atkeys[63].alt_key = 37;
        atkeys[63].key = 70;           //?
        atkeys[64].alt_key = 37;
        atkeys[64].key = 38;           //@

        atkeys[65].alt_key = 37;
        atkeys[65].key = 131;          //a
        atkeys[66].alt_key = 37;
        atkeys[66].key = 102;          //b
        atkeys[67].alt_key = 37;
        atkeys[67].key = 118;          //c
        atkeys[68].alt_key = 37;
        atkeys[68].key = 117;          //d
        atkeys[69].alt_key = 37;
        atkeys[69].key = 114;          //e
        atkeys[70].alt_key = 37;
        atkeys[70].key = 101;          //f
        atkeys[71].alt_key = 37;
        atkeys[71].key = 100;          //g
        atkeys[72].alt_key = 37;
        atkeys[72].key = 84;           //h
        atkeys[73].alt_key = 37;
        atkeys[73].key = 67;           //i
        atkeys[74].alt_key = 37;
        atkeys[74].key = 85;           //j
        atkeys[75].alt_key = 37;
        atkeys[75].key = 69;           //k
        atkeys[76].alt_key = 37;
        atkeys[76].key = 68;           //l
        atkeys[77].alt_key = 37;
        atkeys[77].key = 53;           //m
        atkeys[78].alt_key = 37;
        atkeys[78].key = 86;           //n
        atkeys[79].alt_key = 37;
        atkeys[79].key = 66;           //o
        atkeys[80].alt_key = 37;
        atkeys[80].key = 51;           //p
        atkeys[81].alt_key = 37;
        atkeys[81].key = 133;          //q
        atkeys[82].alt_key = 37;
        atkeys[82].key = 98;           //r
        atkeys[83].alt_key = 37;
        atkeys[83].key = 116;          //s
        atkeys[84].alt_key = 37;
        atkeys[84].key = 99;           //t
        atkeys[85].alt_key = 37;
        atkeys[85].key = 82;           //u
        atkeys[86].alt_key = 37;
        atkeys[86].key = 103;          //v
        atkeys[87].alt_key = 37;
        atkeys[87].key = 135;          //w
        atkeys[88].alt_key = 37;
        atkeys[88].key = 119;          //x
        atkeys[89].alt_key = 37;
        atkeys[89].key = 83;           //y
        atkeys[90].alt_key = 37;
        atkeys[90].key = 115;          //z

        atkeys[91].alt_key = 37;
        atkeys[91].key = 49;           //[
        atkeys[92].alt_key = 39;
        atkeys[92].key = 38;           //backslash
        atkeys[93].key = 96;           //]

        atkeys[94].key = 50;           //^
        atkeys[95].alt_key = 37;
        atkeys[95].key = 48;           //_

        atkeys[97].key = 131;          //a
        atkeys[98].key = 102;          //b
        atkeys[99].key = 118;          //c
        atkeys[100].key = 117;         //d
        atkeys[101].key = 114;         //e
        atkeys[102].key = 101;         //f
        atkeys[103].key = 100;         //g
        atkeys[104].key = 84;          //h
        atkeys[105].key = 67;          //i
        atkeys[106].key = 85;          //j
        atkeys[107].key = 69;          //k
        atkeys[108].key = 68;          //l
        atkeys[109].key = 53;          //m
        atkeys[110].key = 86;          //n
        atkeys[111].key = 66;          //o
        atkeys[112].key = 51;          //p
        atkeys[113].key = 133;         //q
        atkeys[114].key = 98;          //r
        atkeys[115].key = 116;         //s
        atkeys[116].key = 99;          //t
        atkeys[117].key = 82;          //u
        atkeys[118].key = 103;         //v
        atkeys[119].key = 135;         //w
        atkeys[120].key = 119;         //x
        atkeys[121].key = 83;          //y
        atkeys[122].key = 115;         //z

        atkeys[124].alt_key = 37;
        atkeys[124].key = 50;          //¦
        atkeys[126].alt_key = 39;
        atkeys[126].key = 129;         //~
    } else {
        atkeys[10].key = 34;           //enter
        atkeys[27].key = 130;          //esc
        atkeys[32].key = 87;           //space

        atkeys[33].alt_key = 37;
        atkeys[33].key = 128;          //!
        atkeys[34].alt_key = 37;
        atkeys[34].key = 129;          //"
        atkeys[35].alt_key = 37;
        atkeys[35].key = 113;          //#
        atkeys[36].alt_key = 37;
        atkeys[36].key = 112;          //$
        atkeys[37].alt_key = 37;
        atkeys[37].key = 97;           //%
        atkeys[38].alt_key = 37;
        atkeys[38].key = 96;           //&
        atkeys[39].alt_key = 37;
        atkeys[39].key = 81;           //'
        atkeys[40].alt_key = 37;
        atkeys[40].key = 80;           //(
        atkeys[41].alt_key = 37;
        atkeys[41].key = 65;           //)
        atkeys[42].alt_key = 37;
        atkeys[42].key = 53;           //*
        atkeys[43].alt_key = 37;
        atkeys[43].key = 52;           //+

        atkeys[44].key = 71;           //,
        atkeys[45].key = 49;           //-
        atkeys[46].key = 55;           //.
        atkeys[47].key = 54;           ///

        atkeys[48].key = 64;           //0
        atkeys[49].key = 128;          //1
        atkeys[50].key = 129;          //2
        atkeys[51].key = 113;          //3
        atkeys[52].key = 112;          //4
        atkeys[53].key = 97;           //5
        atkeys[54].key = 96;           //6
        atkeys[55].key = 81;           //7
        atkeys[56].key = 80;           //8
        atkeys[57].key = 65;           //9

        atkeys[58].key = 53;           //:
        atkeys[59].key = 52;           //;

        atkeys[60].alt_key = 37;
        atkeys[60].key = 71;           //<
        atkeys[61].alt_key = 37;
        atkeys[61].key = 49;           //=
        atkeys[62].alt_key = 37;
        atkeys[62].key = 55;           //>

        atkeys[63].alt_key = 37;
        atkeys[63].key = 54;           //?
        atkeys[64].key = 50;           //@

        atkeys[65].alt_key = 37;
        atkeys[65].key = 133;          //a
        atkeys[66].alt_key = 37;
        atkeys[66].key = 102;          //b
        atkeys[67].alt_key = 37;
        atkeys[67].key = 118;          //c
        atkeys[68].alt_key = 37;
        atkeys[68].key = 117;          //d
        atkeys[69].alt_key = 37;
        atkeys[69].key = 114;          //e
        atkeys[70].alt_key = 37;
        atkeys[70].key = 101;          //f
        atkeys[71].alt_key = 37;
        atkeys[71].key = 100;          //g
        atkeys[72].alt_key = 37;
        atkeys[72].key = 84;           //h
        atkeys[73].alt_key = 37;
        atkeys[73].key = 67;           //i
        atkeys[74].alt_key = 37;
        atkeys[74].key = 85;           //j
        atkeys[75].alt_key = 37;
        atkeys[75].key = 69;           //k
        atkeys[76].alt_key = 37;
        atkeys[76].key = 68;           //l
        atkeys[77].alt_key = 37;
        atkeys[77].key = 70;           //m
        atkeys[78].alt_key = 37;
        atkeys[78].key = 86;           //n
        atkeys[79].alt_key = 37;
        atkeys[79].key = 66;           //o
        atkeys[80].alt_key = 37;
        atkeys[80].key = 51;           //p
        atkeys[81].alt_key = 37;
        atkeys[81].key = 131;          //q
        atkeys[82].alt_key = 37;
        atkeys[82].key = 98;           //r
        atkeys[83].alt_key = 37;
        atkeys[83].key = 116;          //s
        atkeys[84].alt_key = 37;
        atkeys[84].key = 99;           //t
        atkeys[85].alt_key = 37;
        atkeys[85].key = 82;           //u
        atkeys[86].alt_key = 37;
        atkeys[86].key = 103;          //v
        atkeys[87].alt_key = 37;
        atkeys[87].key = 115;          //w
        atkeys[88].alt_key = 37;
        atkeys[88].key = 119;          //x
        atkeys[89].alt_key = 37;
        atkeys[89].key = 83;           //y
        atkeys[90].alt_key = 37;
        atkeys[90].key = 135;          //z

        atkeys[91].key = 33;           //[
        atkeys[92].key = 38;           //backslash
        atkeys[93].key = 35;           //]
        atkeys[94].key = 48;           //^
        atkeys[95].alt_key = 37;
        atkeys[95].key = 64;           //_
        atkeys[96].alt_key = 37;
        atkeys[96].key = 38;           //`

        atkeys[97].key = 133;          //a
        atkeys[98].key = 102;          //b
        atkeys[99].key = 118;          //c
        atkeys[100].key = 117;         //d
        atkeys[101].key = 114;         //e
        atkeys[102].key = 101;         //f
        atkeys[103].key = 100;         //g
        atkeys[104].key = 84;          //h
        atkeys[105].key = 67;          //i
        atkeys[106].key = 85;          //j
        atkeys[107].key = 69;          //k
        atkeys[108].key = 68;          //l
        atkeys[109].key = 70;          //m
        atkeys[110].key = 86;          //n
        atkeys[111].key = 66;          //o
        atkeys[112].key = 51;          //p
        atkeys[113].key = 131;         //q
        atkeys[114].key = 98;          //r
        atkeys[115].key = 116;         //s
        atkeys[116].key = 99;          //t
        atkeys[117].key = 82;          //u
        atkeys[118].key = 103;         //v
        atkeys[119].key = 115;         //w
        atkeys[120].key = 119;         //x
        atkeys[121].key = 83;          //y
        atkeys[122].key = 135;         //z

        atkeys[123].alt_key = 37;
        atkeys[123].key = 33;          //{
        atkeys[124].alt_key = 37;
        atkeys[124].key = 50;          //¦
        atkeys[125].alt_key = 37;
        atkeys[125].key = 35;          //}
        atkeys[126].alt_key = 39;
        atkeys[126].key = 129;         //~
    }
}
