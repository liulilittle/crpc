// GENERATED FILE -- DO NOT EDIT BY HAND.
// Produced by .opencode/tmp/t34-exec/gen_t34_tables.py.
//
// EBCDIC 26 pages: ICU ibm-*.ucm (Unicode License V3), fixed rev from the
// codepages gate (unicode-org/icu-data rev 6eac2f4d349d9f4a0825103bb41845d8e5ab7add),
// exact |0 mappings only. 420 = ibm-420_X110-1999 (team decision Q3).
// ISCII 10 pages (57002..57011): .NET CodePagesEncodingProvider byte planes
// (byteplane_ref.txt); unassigned slots (which .NET renders as U+003F) are
// emitted unmapped so the strict codec refuses them.
//
// Layout matches codepages_table.inc: per page Lead/Trail/Cp/Len/Width
// delta+zigzag run arrays. EBCDIC pages cover the full byte plane; the
// per-page ascii-shortcut flag lives in charset.cpp (table_for rows).

// ---- per-source sha256 -------------------------------------------
// ibm-cp37    ibm-37_P100-1999.ucm           8ec1b7019dfdab88bc1b607486d928f2de0ace9fa7b5726056fe46c0ce167e15  ebcdic
// ibm-cp273   ibm-273_P100-1999.ucm          0a8fb7cc194d50daccc4b5b73af0892341854233865574d0f53b09567a56be49  ebcdic
// ibm-cp277   ibm-277_P100-1999.ucm          8f212969d38fa5a685a85daffb2187f27dc82d10872d79908a0eadc7a5021db3  ebcdic
// ibm-cp278   ibm-278_P100-1999.ucm          17ca20985ba3e18bf71c392cbbf44ec5412b54d319b1f4ae8378c6a6b3dae9dd  ebcdic
// ibm-cp280   ibm-280_P100-1999.ucm          88d76b3adaf20abcb45b1b66d41bb43d3eeee7126284102afd3aefb7851376fc  ebcdic
// ibm-cp284   ibm-284_P100-1999.ucm          a19fc6ff58a98ad4f656312384ef99f6c4bd9792a4b26b6496aa9c711a41c5dd  ebcdic
// ibm-cp285   ibm-285_P100-1999.ucm          823ae6a766081b952757823367aee64c2376650e9d3160e19513745eac6e82fe  ebcdic
// ibm-cp297   ibm-297_P100-1999.ucm          b597986b401c21cf7365a4d3801f6bb31894a4e67396a74bb17d67512e519c80  ebcdic
// ibm-cp420   ibm-420_X110-1999.ucm          bda13a3422a0d53aebc76a3d48ef28d5bdc447339deeae873c3e8d95f217ff40  ebcdic
// ibm-cp424   ibm-424_P100-1995.ucm          7813d646109b201edce7629f0026b53e0091bc4ffa7147ab81afa760afd0b237  ebcdic
// ibm-cp500   ibm-500_P100-1999.ucm          1370a76b4a7f6e1d85e404e1bc29be49367312c6bc5eea5d707a9dfe3626c0df  ebcdic
// ibm-cp838   ibm-838_P100-1995.ucm          c8b075f2a78c8b0aecb406ff98f1709a05352c1c0ef5349028ba314cd0235261  ebcdic
// ibm-cp870   ibm-870_P100-1999.ucm          b75f0ab1f64ce37d69d51d62fdf357116b1b1f6ae67d164f5ff4af3bba86adc5  ebcdic
// ibm-cp871   ibm-871_P100-1999.ucm          05ac7ae91ac8e3edcb4877d17ab0d1e2cb9a2ca4f30575ba1db951b01e4ac095  ebcdic
// ibm-cp875   ibm-875_P100-1995.ucm          c77699ab4daffc76b16f7201c2204b64703180073d0efcf2dab696fb8a3b4a3d  ebcdic
// ibm-cp1047  ibm-1047_P100-1995.ucm         f6de10bcf4f3316a05e9bba055999c1062a0a0c1968d937a724ed0a72e0f1e55  ebcdic
// ibm-cp1140  ibm-1140_P100-1997.ucm         8f95b217dc6eec1bf0c694b29e952098922e09184a8956d35b3d2061f9e82e24  ebcdic
// ibm-cp1141  ibm-1141_P100-1997.ucm         20f4a0d39aac9d4533b63e01d7cb3c8a2745415218a11008cb65e21dafcb29db  ebcdic
// ibm-cp1142  ibm-1142_P100-1997.ucm         7cc8cb357d427480d20e02995013bae08501fd1f88cc9d6a17c26ad1c3a35ccc  ebcdic
// ibm-cp1143  ibm-1143_P100-1997.ucm         15f34e47ba48e5037e65077bae4d894c7032ff2ff9667e5390bf1dd3d239c9c6  ebcdic
// ibm-cp1144  ibm-1144_P100-1997.ucm         05f90508a3ef58d322ce0f723b6b6d55b004ea4ffdb920e765fb267b93b3c811  ebcdic
// ibm-cp1145  ibm-1145_P100-1997.ucm         19214813c8cda58eb02d17b3d33a9c3681265ec33be0d3f0fb884019f6ab34ca  ebcdic
// ibm-cp1146  ibm-1146_P100-1997.ucm         47cdab6c14ff793a3d0b611c78a5298ed9bf9b79431ad2a4086b9537a1775fe3  ebcdic
// ibm-cp1147  ibm-1147_P100-1997.ucm         a0ff0dc559e6ccc00fa1c461be3eb458b4fe23a6c2d66a13ac62eeaaeb9f54d0  ebcdic
// ibm-cp1148  ibm-1148_P100-1997.ucm         f0f393fa3274ce5e1a966a3ccfb7416051427b98194f19bbb5efc79938007e9e  ebcdic
// ibm-cp1149  ibm-1149_P100-1997.ucm         a9cd03b4d79ef568c8674d2dd24c7920cd33e06cb27bd84a950c9136ae460448  ebcdic
// byteplane_ref.txt (UTF-16)    337208ddbd3543be76ca6ebd5e0f4bebbf9f6548f15decb36bb530075eecfd9e  iscii

// cp 37 EBCDIC (ibm-37_P100-1999.ucm), 190 runs over 256 mapped bytes
constexpr std::uint16_t kEbcdic37Lead[190u] = {
   0u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 4u, 4u, 2u, 4u, 2u, 4u, 2u, 4u, 4u, 2u, 4u, 4u, 4u, 2u, 2u, 2u, 2u,
   2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 4u, 2u, 2u, 4u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u,
   2u, 4u, 4u, 4u, 4u, 2u, 2u, 4u, 4u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 4u, 4u,
   4u, 4u, 4u, 2u, 4u, 4u,
};

constexpr std::uint16_t kEbcdic37Trail[190u] = {
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u,
};

constexpr std::uint32_t kEbcdic37Cp[190u] = {
   0u, 4u, 308u, 293u, 250u, 13u, 48u, 19u, 259u, 4u, 4u, 4u, 4u, 276u, 47u, 249u, 254u, 221u,
   244u, 5u, 229u, 4u, 196u, 4u, 4u, 243u, 26u, 8u, 218u, 4u, 4u, 269u, 4u, 274u, 243u, 250u,
   4u, 289u, 296u, 4u, 267u, 276u, 263u, 12u, 256u, 132u, 4u, 7u, 6u, 4u, 4u, 20u, 157u, 231u,
   28u, 39u, 6u, 162u, 171u, 390u, 4u, 5u, 10u, 4u, 5u, 25u, 379u, 6u, 12u, 1u, 36u, 226u,
   253u, 4u, 294u, 4u, 7u, 6u, 4u, 4u, 20u, 85u, 243u, 13u, 116u, 65u, 372u, 93u, 4u, 5u, 10u,
   4u, 5u, 215u, 75u, 45u, 58u, 49u, 44u, 53u, 364u, 237u, 4u, 4u, 4u, 4u, 132u, 32u, 106u,
   26u, 151u, 1u, 139u, 4u, 4u, 4u, 4u, 112u, 32u, 88u, 91u, 28u, 67u, 34u, 109u, 21u, 4u, 4u,
   4u, 80u, 60u, 34u, 26u, 93u, 159u, 138u, 4u, 36u, 27u, 3u, 30u, 12u, 4u, 197u, 4u, 164u,
   13u, 24u, 70u, 183u, 115u, 4u, 4u, 4u, 4u, 200u, 142u, 4u, 7u, 6u, 239u, 101u, 4u, 4u, 4u,
   4u, 206u, 132u, 3u, 12u, 325u, 310u, 327u, 4u, 4u, 4u, 178u, 68u, 4u, 7u, 6u, 329u, 4u, 4u,
   4u, 4u, 246u, 80u, 3u, 115u,
};

constexpr std::uint16_t kEbcdic37Len[190u] = {
   2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 2u, 2u, 1u, 2u, 1u, 2u, 1u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u,
   1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 2u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u,
   2u, 2u, 2u, 2u, 1u, 1u, 2u, 2u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 2u, 2u, 2u,
   2u, 2u, 1u, 2u, 2u, 1u,
};

constexpr std::uint8_t kEbcdic37Width[190u] = {
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u,
};

// cp 273 EBCDIC (ibm-273_P100-1999.ucm), 191 runs over 256 mapped bytes
constexpr std::uint16_t kEbcdic273Lead[191u] = {
   0u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 4u, 4u, 2u, 4u, 2u, 4u, 2u, 4u, 4u, 2u, 4u, 4u, 4u, 2u, 2u, 2u, 2u,
   2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 4u, 2u, 2u, 4u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 4u, 2u, 2u,
   2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u, 2u,
   4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 4u, 4u,
   4u, 4u, 4u, 2u, 2u, 2u, 4u,
};

constexpr std::uint16_t kEbcdic273Trail[191u] = {
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u,
};

constexpr std::uint32_t kEbcdic273Cp[191u] = {
   0u, 4u, 308u, 293u, 250u, 13u, 48u, 19u, 259u, 4u, 4u, 4u, 4u, 276u, 47u, 249u, 254u, 221u,
   244u, 5u, 229u, 4u, 196u, 4u, 4u, 243u, 26u, 8u, 218u, 4u, 4u, 269u, 4u, 274u, 243u, 250u,
   4u, 289u, 296u, 4u, 267u, 276u, 263u, 12u, 256u, 132u, 205u, 202u, 6u, 4u, 4u, 20u, 89u,
   299u, 28u, 39u, 6u, 19u, 10u, 390u, 4u, 5u, 10u, 4u, 5u, 219u, 188u, 367u, 12u, 1u, 36u,
   70u, 97u, 4u, 294u, 205u, 202u, 6u, 4u, 4u, 20u, 74u, 403u, 13u, 116u, 65u, 372u, 93u, 4u,
   5u, 10u, 4u, 5u, 215u, 75u, 45u, 264u, 255u, 44u, 53u, 364u, 237u, 4u, 4u, 4u, 4u, 132u,
   32u, 106u, 26u, 151u, 1u, 139u, 4u, 4u, 4u, 4u, 112u, 32u, 88u, 91u, 28u, 67u, 34u, 84u,
   215u, 4u, 4u, 4u, 80u, 60u, 34u, 26u, 93u, 23u, 6u, 36u, 27u, 209u, 236u, 12u, 4u, 35u, 95u,
   102u, 13u, 24u, 70u, 26u, 325u, 4u, 4u, 4u, 4u, 200u, 142u, 155u, 152u, 6u, 14u, 355u, 4u,
   4u, 4u, 4u, 206u, 132u, 251u, 248u, 12u, 81u, 66u, 327u, 4u, 4u, 4u, 178u, 68u, 239u, 236u,
   6u, 329u, 4u, 4u, 4u, 4u, 246u, 80u, 251u, 248u, 115u,
};

constexpr std::uint16_t kEbcdic273Len[191u] = {
   2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 2u, 2u, 1u, 2u, 1u, 2u, 1u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u,
   1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 2u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 1u,
   1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u,
   2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 2u, 2u, 2u,
   2u, 2u, 1u, 1u, 1u, 2u, 1u,
};

constexpr std::uint8_t kEbcdic273Width[191u] = {
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u,
};

// cp 277 EBCDIC (ibm-277_P100-1999.ucm), 190 runs over 256 mapped bytes
constexpr std::uint16_t kEbcdic277Lead[190u] = {
   0u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 4u, 4u, 2u, 4u, 2u, 4u, 2u, 4u, 4u, 2u, 4u, 4u, 4u, 2u, 2u, 2u, 2u,
   2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 4u, 2u, 2u, 4u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 4u, 2u, 2u,
   2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u, 2u,
   4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 4u, 4u,
   4u, 4u, 4u, 2u, 4u, 4u,
};

constexpr std::uint16_t kEbcdic277Trail[190u] = {
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u,
};

constexpr std::uint32_t kEbcdic277Cp[190u] = {
   0u, 4u, 308u, 293u, 250u, 13u, 48u, 19u, 259u, 4u, 4u, 4u, 4u, 276u, 47u, 249u, 254u, 221u,
   244u, 5u, 229u, 4u, 196u, 4u, 4u, 243u, 26u, 8u, 218u, 4u, 4u, 269u, 4u, 274u, 243u, 250u,
   4u, 289u, 296u, 4u, 267u, 276u, 263u, 12u, 256u, 132u, 4u, 7u, 6u, 203u, 212u, 20u, 411u,
   22u, 28u, 39u, 6u, 19u, 10u, 390u, 4u, 5u, 10u, 4u, 5u, 25u, 117u, 66u, 309u, 1u, 36u, 70u,
   97u, 4u, 294u, 4u, 7u, 6u, 317u, 326u, 20u, 78u, 407u, 13u, 116u, 65u, 208u, 70u, 4u, 5u,
   10u, 4u, 5u, 215u, 75u, 280u, 36u, 353u, 44u, 53u, 60u, 66u, 4u, 4u, 4u, 4u, 132u, 32u,
   106u, 26u, 151u, 1u, 139u, 4u, 4u, 4u, 4u, 112u, 32u, 125u, 122u, 185u, 4u, 176u, 142u,
   273u, 4u, 4u, 4u, 80u, 60u, 34u, 26u, 93u, 23u, 6u, 36u, 27u, 3u, 30u, 12u, 4u, 35u, 95u,
   102u, 13u, 24u, 70u, 30u, 329u, 4u, 4u, 4u, 4u, 200u, 142u, 4u, 7u, 6u, 31u, 309u, 4u, 4u,
   4u, 4u, 206u, 132u, 249u, 246u, 12u, 325u, 310u, 327u, 4u, 4u, 4u, 178u, 68u, 4u, 7u, 6u,
   329u, 4u, 4u, 4u, 4u, 246u, 80u, 3u, 115u,
};

constexpr std::uint16_t kEbcdic277Len[190u] = {
   2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 2u, 2u, 1u, 2u, 1u, 2u, 1u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u,
   1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 2u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 1u,
   1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u,
   2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 2u, 2u, 2u,
   2u, 2u, 1u, 2u, 2u, 1u,
};

constexpr std::uint8_t kEbcdic277Width[190u] = {
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u,
};

// cp 278 EBCDIC (ibm-278_P100-1999.ucm), 190 runs over 256 mapped bytes
constexpr std::uint16_t kEbcdic278Lead[190u] = {
   0u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 4u, 4u, 2u, 4u, 2u, 4u, 2u, 4u, 4u, 2u, 4u, 4u, 4u, 2u, 2u, 2u, 2u,
   2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 4u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 2u, 4u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 4u, 2u, 2u,
   2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u, 2u,
   4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 4u, 4u,
   4u, 4u, 4u, 2u, 4u, 4u,
};

constexpr std::uint16_t kEbcdic278Trail[190u] = {
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u,
};

constexpr std::uint32_t kEbcdic278Cp[190u] = {
   0u, 4u, 308u, 293u, 250u, 13u, 48u, 19u, 259u, 4u, 4u, 4u, 4u, 276u, 47u, 249u, 254u, 221u,
   244u, 5u, 229u, 4u, 196u, 4u, 4u, 243u, 26u, 8u, 218u, 4u, 4u, 269u, 4u, 274u, 243u, 250u,
   4u, 289u, 296u, 4u, 267u, 276u, 263u, 12u, 256u, 132u, 205u, 202u, 6u, 203u, 212u, 20u,
   147u, 241u, 28u, 39u, 6u, 19u, 10u, 116u, 276u, 3u, 10u, 4u, 5u, 25u, 117u, 66u, 309u, 1u,
   36u, 70u, 97u, 4u, 294u, 317u, 314u, 6u, 317u, 326u, 20u, 74u, 403u, 13u, 116u, 65u, 372u,
   311u, 220u, 3u, 10u, 4u, 5u, 58u, 349u, 276u, 36u, 349u, 44u, 53u, 364u, 237u, 4u, 4u, 4u,
   4u, 132u, 32u, 106u, 26u, 151u, 1u, 139u, 4u, 4u, 4u, 4u, 112u, 32u, 88u, 91u, 28u, 209u,
   176u, 142u, 273u, 4u, 4u, 4u, 80u, 60u, 34u, 26u, 93u, 23u, 6u, 36u, 27u, 155u, 182u, 12u,
   4u, 35u, 95u, 102u, 13u, 24u, 70u, 26u, 325u, 4u, 4u, 4u, 4u, 200u, 142u, 155u, 152u, 6u,
   31u, 309u, 4u, 4u, 4u, 4u, 206u, 132u, 249u, 246u, 12u, 107u, 92u, 327u, 4u, 4u, 4u, 178u,
   68u, 295u, 292u, 6u, 329u, 4u, 4u, 4u, 4u, 246u, 80u, 3u, 115u,
};

constexpr std::uint16_t kEbcdic278Len[190u] = {
   2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 2u, 2u, 1u, 2u, 1u, 2u, 1u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u,
   1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 1u, 2u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 1u,
   1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u,
   2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 2u, 2u, 2u,
   2u, 2u, 1u, 2u, 2u, 1u,
};

constexpr std::uint8_t kEbcdic278Width[190u] = {
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u,
};

// cp 280 EBCDIC (ibm-280_P100-1999.ucm), 193 runs over 256 mapped bytes
constexpr std::uint16_t kEbcdic280Lead[193u] = {
   0u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 4u, 4u, 2u, 4u, 2u, 4u, 2u, 4u, 4u, 2u, 4u, 4u, 4u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 4u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 4u, 2u, 2u,
   4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u,
   4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u,
   2u, 4u, 4u, 4u, 4u, 4u, 2u, 4u, 4u,
};

constexpr std::uint16_t kEbcdic280Trail[193u] = {
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
};

constexpr std::uint32_t kEbcdic280Cp[193u] = {
   0u, 4u, 308u, 293u, 250u, 13u, 48u, 19u, 259u, 4u, 4u, 4u, 4u, 276u, 47u, 249u, 254u, 221u,
   244u, 5u, 229u, 4u, 196u, 4u, 4u, 243u, 26u, 8u, 218u, 4u, 4u, 269u, 4u, 274u, 243u, 250u,
   4u, 289u, 296u, 4u, 267u, 276u, 263u, 12u, 256u, 132u, 4u, 209u, 204u, 4u, 4u, 273u, 298u,
   129u, 259u, 28u, 39u, 6u, 19u, 10u, 110u, 282u, 217u, 224u, 4u, 225u, 194u, 20u, 393u, 12u,
   1u, 36u, 70u, 97u, 4u, 294u, 4u, 7u, 6u, 4u, 4u, 20u, 66u, 395u, 13u, 116u, 65u, 372u, 93u,
   4u, 5u, 10u, 4u, 5u, 90u, 381u, 210u, 8u, 255u, 44u, 53u, 364u, 237u, 4u, 4u, 4u, 4u, 132u,
   32u, 106u, 26u, 151u, 171u, 30u, 4u, 4u, 4u, 4u, 112u, 32u, 88u, 91u, 28u, 67u, 34u, 110u,
   241u, 4u, 4u, 4u, 80u, 60u, 34u, 26u, 93u, 23u, 253u, 260u, 36u, 27u, 209u, 236u, 12u, 4u,
   35u, 95u, 102u, 13u, 24u, 70u, 18u, 317u, 4u, 4u, 4u, 4u, 200u, 142u, 4u, 159u, 154u, 4u,
   25u, 315u, 4u, 4u, 4u, 4u, 206u, 132u, 309u, 308u, 10u, 47u, 32u, 327u, 4u, 4u, 4u, 178u,
   68u, 4u, 7u, 6u, 329u, 4u, 4u, 4u, 4u, 246u, 80u, 3u, 115u,
};

constexpr std::uint16_t kEbcdic280Len[193u] = {
   2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 2u, 2u, 1u, 2u, 1u, 2u, 1u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 2u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u,
   2u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u,
   2u, 2u, 2u, 2u, 2u, 1u, 2u, 2u, 1u,
};

constexpr std::uint8_t kEbcdic280Width[193u] = {
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
};

// cp 284 EBCDIC (ibm-284_P100-1999.ucm), 189 runs over 256 mapped bytes
constexpr std::uint16_t kEbcdic284Lead[189u] = {
   0u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 4u, 4u, 2u, 4u, 2u, 4u, 2u, 4u, 4u, 2u, 4u, 4u, 4u, 2u, 2u, 2u, 2u,
   2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 4u, 2u, 2u, 4u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 4u, 2u, 2u,
   2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u, 2u,
   4u, 4u, 4u, 4u, 2u, 2u, 4u, 4u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 4u, 4u, 4u,
   4u, 4u, 2u, 4u, 4u,
};

constexpr std::uint16_t kEbcdic284Trail[189u] = {
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u,
};

constexpr std::uint32_t kEbcdic284Cp[189u] = {
   0u, 4u, 308u, 293u, 250u, 13u, 48u, 19u, 259u, 4u, 4u, 4u, 4u, 276u, 47u, 249u, 254u, 221u,
   244u, 5u, 229u, 4u, 196u, 4u, 4u, 243u, 26u, 8u, 218u, 4u, 4u, 269u, 4u, 274u, 243u, 250u,
   4u, 289u, 296u, 4u, 267u, 276u, 263u, 12u, 256u, 132u, 4u, 7u, 6u, 4u, 4u, 129u, 149u, 89u,
   28u, 39u, 6u, 162u, 171u, 390u, 4u, 5u, 10u, 4u, 5u, 25u, 259u, 113u, 12u, 1u, 36u, 226u,
   253u, 4u, 294u, 4u, 7u, 6u, 4u, 4u, 327u, 412u, 393u, 13u, 116u, 65u, 372u, 93u, 4u, 5u,
   10u, 4u, 5u, 215u, 75u, 302u, 289u, 49u, 44u, 53u, 364u, 237u, 4u, 4u, 4u, 4u, 132u, 32u,
   106u, 26u, 151u, 1u, 139u, 4u, 4u, 4u, 4u, 112u, 32u, 88u, 91u, 28u, 67u, 34u, 25u, 105u,
   4u, 4u, 4u, 80u, 60u, 34u, 26u, 93u, 23u, 6u, 36u, 27u, 3u, 30u, 12u, 4u, 191u, 121u, 284u,
   97u, 108u, 70u, 183u, 115u, 4u, 4u, 4u, 4u, 200u, 142u, 4u, 7u, 6u, 239u, 101u, 4u, 4u, 4u,
   4u, 206u, 132u, 3u, 12u, 325u, 310u, 327u, 4u, 4u, 4u, 178u, 68u, 4u, 7u, 6u, 329u, 4u, 4u,
   4u, 4u, 246u, 80u, 3u, 115u,
};

constexpr std::uint16_t kEbcdic284Len[189u] = {
   2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 2u, 2u, 1u, 2u, 1u, 2u, 1u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u,
   1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 2u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 1u,
   1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u,
   2u, 2u, 2u, 1u, 1u, 2u, 2u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 2u, 2u, 2u, 2u,
   2u, 1u, 2u, 2u, 1u,
};

constexpr std::uint8_t kEbcdic284Width[189u] = {
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u,
};

// cp 285 EBCDIC (ibm-285_P100-1999.ucm), 190 runs over 256 mapped bytes
constexpr std::uint16_t kEbcdic285Lead[190u] = {
   0u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 4u, 4u, 2u, 4u, 2u, 4u, 2u, 4u, 4u, 2u, 4u, 4u, 4u, 2u, 2u, 2u, 2u,
   2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 4u, 2u, 2u, 4u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u,
   2u, 4u, 4u, 4u, 4u, 2u, 2u, 4u, 4u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 4u, 4u,
   4u, 4u, 4u, 2u, 4u, 4u,
};

constexpr std::uint16_t kEbcdic285Trail[190u] = {
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u,
};

constexpr std::uint32_t kEbcdic285Cp[190u] = {
   0u, 4u, 308u, 293u, 250u, 13u, 48u, 19u, 259u, 4u, 4u, 4u, 4u, 276u, 47u, 249u, 254u, 221u,
   244u, 5u, 229u, 4u, 196u, 4u, 4u, 243u, 26u, 8u, 218u, 4u, 4u, 269u, 4u, 274u, 243u, 250u,
   4u, 289u, 296u, 4u, 267u, 276u, 263u, 12u, 256u, 132u, 4u, 7u, 6u, 4u, 4u, 20u, 409u, 20u,
   28u, 39u, 6u, 162u, 171u, 390u, 4u, 5u, 10u, 4u, 5u, 25u, 379u, 260u, 241u, 1u, 36u, 226u,
   253u, 4u, 294u, 4u, 7u, 6u, 4u, 4u, 20u, 85u, 243u, 13u, 116u, 65u, 372u, 93u, 4u, 5u, 10u,
   4u, 5u, 215u, 75u, 45u, 58u, 49u, 44u, 53u, 364u, 237u, 4u, 4u, 4u, 4u, 132u, 32u, 106u,
   26u, 151u, 1u, 139u, 4u, 4u, 4u, 4u, 112u, 32u, 88u, 91u, 28u, 67u, 34u, 11u, 119u, 4u, 4u,
   4u, 80u, 60u, 34u, 26u, 93u, 23u, 141u, 148u, 36u, 27u, 3u, 30u, 12u, 4u, 191u, 1u, 66u,
   84u, 24u, 70u, 183u, 115u, 4u, 4u, 4u, 4u, 200u, 142u, 4u, 7u, 6u, 239u, 101u, 4u, 4u, 4u,
   4u, 206u, 132u, 3u, 12u, 325u, 310u, 327u, 4u, 4u, 4u, 178u, 68u, 4u, 7u, 6u, 329u, 4u, 4u,
   4u, 4u, 246u, 80u, 3u, 115u,
};

constexpr std::uint16_t kEbcdic285Len[190u] = {
   2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 2u, 2u, 1u, 2u, 1u, 2u, 1u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u,
   1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 2u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u,
   2u, 2u, 2u, 2u, 1u, 1u, 2u, 2u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 2u, 2u, 2u,
   2u, 2u, 1u, 2u, 2u, 1u,
};

constexpr std::uint8_t kEbcdic285Width[190u] = {
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u,
};

// cp 297 EBCDIC (ibm-297_P100-1999.ucm), 192 runs over 256 mapped bytes
constexpr std::uint16_t kEbcdic297Lead[192u] = {
   0u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 4u, 4u, 2u, 4u, 2u, 4u, 2u, 4u, 4u, 2u, 4u, 4u, 4u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 4u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 4u, 2u, 2u,
   4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u,
   4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u,
   2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u,
   4u, 4u, 4u, 4u, 4u, 2u, 4u, 4u,
};

constexpr std::uint16_t kEbcdic297Trail[192u] = {
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
};

constexpr std::uint32_t kEbcdic297Cp[192u] = {
   0u, 4u, 308u, 293u, 250u, 13u, 48u, 19u, 259u, 4u, 4u, 4u, 4u, 276u, 47u, 249u, 254u, 221u,
   244u, 5u, 229u, 4u, 196u, 4u, 4u, 243u, 26u, 8u, 218u, 4u, 4u, 269u, 4u, 274u, 243u, 250u,
   4u, 289u, 296u, 4u, 267u, 276u, 263u, 12u, 256u, 132u, 4u, 327u, 322u, 4u, 4u, 273u, 298u,
   129u, 259u, 28u, 39u, 6u, 19u, 10u, 170u, 222u, 217u, 224u, 4u, 5u, 25u, 111u, 261u, 12u,
   1u, 36u, 70u, 97u, 4u, 294u, 4u, 7u, 6u, 4u, 4u, 20u, 80u, 409u, 13u, 116u, 65u, 372u, 93u,
   4u, 5u, 10u, 4u, 5u, 45u, 245u, 210u, 122u, 369u, 44u, 53u, 364u, 237u, 4u, 4u, 4u, 4u,
   132u, 32u, 106u, 26u, 151u, 171u, 30u, 4u, 4u, 4u, 4u, 112u, 32u, 88u, 91u, 28u, 67u, 135u,
   144u, 105u, 4u, 4u, 4u, 80u, 60u, 34u, 26u, 93u, 23u, 253u, 260u, 36u, 27u, 151u, 178u, 12u,
   4u, 35u, 95u, 102u, 97u, 108u, 70u, 36u, 335u, 4u, 4u, 4u, 4u, 200u, 142u, 4u, 7u, 6u, 25u,
   315u, 4u, 4u, 4u, 4u, 206u, 132u, 169u, 168u, 10u, 47u, 32u, 327u, 4u, 4u, 4u, 178u, 68u,
   4u, 7u, 6u, 329u, 4u, 4u, 4u, 4u, 246u, 80u, 3u, 115u,
};

constexpr std::uint16_t kEbcdic297Len[192u] = {
   2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 2u, 2u, 1u, 2u, 1u, 2u, 1u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 2u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u,
   2u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u,
   1u, 2u, 2u, 2u, 2u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 2u,
   2u, 2u, 2u, 2u, 1u, 2u, 2u, 1u,
};

constexpr std::uint8_t kEbcdic297Width[192u] = {
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
};

// cp 420 EBCDIC (ibm-420_X110-1999.ucm), 180 runs over 247 mapped bytes, 9 unmapped
constexpr std::uint16_t kEbcdic420Lead[180u] = {
   0u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 4u, 4u, 2u, 4u, 2u, 4u, 2u, 4u, 4u, 2u, 4u, 4u, 4u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 6u, 4u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 4u, 4u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u,
   4u, 2u, 2u, 4u, 2u, 2u, 4u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 8u, 4u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 4u, 4u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u,
   2u, 2u, 4u, 2u, 4u, 4u, 4u, 4u, 4u, 6u, 4u, 2u, 4u, 4u, 4u, 4u, 6u, 4u, 4u,
};

constexpr std::uint16_t kEbcdic420Trail[180u] = {
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
};

constexpr std::uint32_t kEbcdic420Cp[180u] = {
   0u, 4u, 308u, 293u, 250u, 13u, 48u, 19u, 259u, 4u, 4u, 4u, 4u, 276u, 47u, 249u, 254u, 221u,
   244u, 5u, 229u, 4u, 196u, 4u, 4u, 243u, 26u, 8u, 218u, 4u, 4u, 269u, 4u, 274u, 243u, 250u,
   4u, 289u, 296u, 4u, 267u, 276u, 263u, 12u, 256u, 2914u, 127064u, 127097u, 13206u, 13267u,
   127170u, 127165u, 2817u, 231u, 28u, 39u, 6u, 162u, 171u, 130236u, 127167u, 4u, 127184u,
   127179u, 127186u, 130271u, 6u, 12u, 1u, 36u, 226u, 253u, 4u, 3060u, 127196u, 127191u,
   127200u, 127197u, 127206u, 127203u, 2829u, 243u, 13u, 116u, 65u, 130250u, 127209u, 127218u,
   127215u, 4u, 4u, 127232u, 127309u, 2979u, 45u, 58u, 49u, 44u, 53u, 3108u, 2981u, 4u, 4u, 4u,
   4u, 130204u, 127235u, 127244u, 127241u, 127250u, 127247u, 2969u, 4u, 4u, 4u, 4u, 2958u,
   127266u, 4u, 127267u, 127272u, 129965u, 263u, 4u, 4u, 4u, 130222u, 127261u, 127268u,
   127265u, 127274u, 127271u, 127280u, 127277u, 127330u, 4u, 8u, 55u, 127283u, 127292u,
   127289u, 127298u, 127295u, 87u, 2995u, 4u, 4u, 4u, 4u, 200u, 130172u, 2u, 127303u, 81u,
   2985u, 4u, 4u, 4u, 4u, 3054u, 127310u, 127307u, 127312u, 127267u, 2833u, 263u, 4u, 4u, 4u,
   3088u, 4u, 4u, 3177u, 4u, 4u, 4u, 4u, 3164u, 4u, 2961u,
};

constexpr std::uint16_t kEbcdic420Len[180u] = {
   2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 2u, 2u, 1u, 2u, 1u, 2u, 1u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 2u, 2u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u,
   1u, 1u, 2u, 1u, 1u, 2u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u,
   1u, 2u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 2u, 1u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 1u,
};

constexpr std::uint8_t kEbcdic420Width[180u] = {
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
};

// cp 424 EBCDIC (ibm-424_P100-1995.ucm), 154 runs over 218 mapped bytes, 38 unmapped
constexpr std::uint16_t kEbcdic424Lead[154u] = {
   0u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 4u, 4u, 2u, 4u, 2u, 4u, 2u, 4u, 4u, 2u, 4u, 4u, 4u, 2u, 2u, 2u, 4u,
   4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 6u, 6u, 8u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u,
   4u, 2u, 2u, 8u, 2u, 2u, 4u, 4u, 4u, 4u, 8u, 4u, 2u, 2u, 2u, 4u, 4u, 4u, 14u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 12u, 2u, 4u, 4u, 4u,
   4u, 2u, 12u, 2u, 2u, 4u, 4u, 4u, 4u, 12u, 4u, 4u, 4u, 4u, 4u, 10u,
};

constexpr std::uint16_t kEbcdic424Trail[154u] = {
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
};

constexpr std::uint32_t kEbcdic424Cp[154u] = {
   0u, 4u, 308u, 293u, 250u, 13u, 48u, 19u, 259u, 4u, 4u, 4u, 4u, 276u, 47u, 249u, 254u, 221u,
   244u, 5u, 229u, 4u, 196u, 4u, 4u, 243u, 26u, 8u, 218u, 4u, 4u, 269u, 4u, 274u, 243u, 250u,
   4u, 289u, 296u, 4u, 267u, 276u, 263u, 12u, 2912u, 4u, 4u, 4u, 4u, 2667u, 231u, 28u, 39u, 6u,
   162u, 171u, 2918u, 4u, 4u, 4u, 4u, 2943u, 6u, 12u, 1u, 36u, 226u, 253u, 4u, 2918u, 4u, 4u,
   4u, 2691u, 243u, 13u, 116u, 65u, 2904u, 2707u, 16110u, 16237u, 75u, 45u, 58u, 49u, 44u, 53u,
   126u, 4u, 4u, 4u, 4u, 132u, 32u, 19u, 1u, 139u, 4u, 4u, 4u, 4u, 140u, 39u, 34u, 109u, 21u,
   4u, 4u, 4u, 106u, 159u, 138u, 4u, 16122u, 16113u, 3u, 30u, 12u, 4u, 197u, 4u, 16322u,
   16171u, 24u, 70u, 183u, 115u, 4u, 4u, 4u, 4u, 200u, 95u, 101u, 4u, 4u, 4u, 4u, 206u, 185u,
   310u, 327u, 4u, 4u, 4u, 178u, 259u, 4u, 4u, 4u, 4u, 246u, 39u,
};

constexpr std::uint16_t kEbcdic424Len[154u] = {
   2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 2u, 2u, 1u, 2u, 1u, 2u, 1u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 2u,
   2u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u,
   1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 2u, 2u, 2u,
   1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 2u, 2u, 2u, 2u, 2u, 1u, 1u,
};

constexpr std::uint8_t kEbcdic424Width[154u] = {
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
};

// cp 500 EBCDIC (ibm-500_P100-1999.ucm), 189 runs over 256 mapped bytes
constexpr std::uint16_t kEbcdic500Lead[189u] = {
   0u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 4u, 4u, 2u, 4u, 2u, 4u, 2u, 4u, 4u, 2u, 4u, 4u, 4u, 2u, 2u, 2u, 2u,
   2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 4u, 2u, 2u, 4u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 4u, 2u, 2u,
   2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u, 2u,
   4u, 4u, 4u, 4u, 2u, 2u, 4u, 4u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 4u, 4u, 4u,
   4u, 4u, 2u, 4u, 4u,
};

constexpr std::uint16_t kEbcdic500Trail[189u] = {
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u,
};

constexpr std::uint32_t kEbcdic500Cp[189u] = {
   0u, 4u, 308u, 293u, 250u, 13u, 48u, 19u, 259u, 4u, 4u, 4u, 4u, 276u, 47u, 249u, 254u, 221u,
   244u, 5u, 229u, 4u, 196u, 4u, 4u, 243u, 26u, 8u, 218u, 4u, 4u, 269u, 4u, 274u, 243u, 250u,
   4u, 289u, 296u, 4u, 267u, 276u, 263u, 12u, 256u, 132u, 4u, 7u, 6u, 4u, 4u, 20u, 299u, 89u,
   28u, 39u, 6u, 19u, 10u, 390u, 4u, 5u, 10u, 4u, 5u, 25u, 259u, 113u, 12u, 1u, 36u, 70u, 97u,
   4u, 294u, 4u, 7u, 6u, 4u, 4u, 20u, 85u, 243u, 13u, 116u, 65u, 372u, 93u, 4u, 5u, 10u, 4u,
   5u, 215u, 75u, 45u, 58u, 49u, 44u, 53u, 364u, 237u, 4u, 4u, 4u, 4u, 132u, 32u, 106u, 26u,
   151u, 1u, 139u, 4u, 4u, 4u, 4u, 112u, 32u, 88u, 91u, 28u, 67u, 34u, 109u, 21u, 4u, 4u, 4u,
   80u, 60u, 34u, 26u, 93u, 23u, 6u, 36u, 27u, 3u, 30u, 12u, 4u, 35u, 95u, 102u, 13u, 24u, 70u,
   183u, 115u, 4u, 4u, 4u, 4u, 200u, 142u, 4u, 7u, 6u, 239u, 101u, 4u, 4u, 4u, 4u, 206u, 132u,
   3u, 12u, 325u, 310u, 327u, 4u, 4u, 4u, 178u, 68u, 4u, 7u, 6u, 329u, 4u, 4u, 4u, 4u, 246u,
   80u, 3u, 115u,
};

constexpr std::uint16_t kEbcdic500Len[189u] = {
   2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 2u, 2u, 1u, 2u, 1u, 2u, 1u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u,
   1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 2u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 1u,
   1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u,
   2u, 2u, 2u, 1u, 1u, 2u, 2u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 2u, 2u, 2u, 2u,
   2u, 1u, 2u, 2u, 1u,
};

constexpr std::uint8_t kEbcdic500Width[189u] = {
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u,
};

// cp 838 EBCDIC (ibm-838_P100-1995.ucm), 163 runs over 251 mapped bytes, 5 unmapped
constexpr std::uint16_t kEbcdic838Lead[163u] = {
   0u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 4u, 4u, 2u, 4u, 2u, 4u, 2u, 4u, 4u, 2u, 4u, 4u, 4u, 2u, 2u, 2u, 2u,
   4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 4u, 4u, 4u, 2u, 4u, 4u, 4u, 4u, 2u, 4u, 4u, 4u, 2u, 2u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 2u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 2u,
   2u, 4u, 4u, 4u, 4u, 2u, 2u, 4u, 4u, 2u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 6u,
};

constexpr std::uint16_t kEbcdic838Trail[163u] = {
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u,
};

constexpr std::uint32_t kEbcdic838Cp[163u] = {
   0u, 4u, 308u, 293u, 250u, 13u, 48u, 19u, 259u, 4u, 4u, 4u, 4u, 276u, 47u, 249u, 254u, 221u,
   244u, 5u, 229u, 4u, 196u, 4u, 4u, 243u, 26u, 8u, 218u, 4u, 4u, 269u, 4u, 274u, 243u, 250u,
   4u, 289u, 296u, 4u, 267u, 276u, 263u, 12u, 256u, 6850u, 4u, 4u, 4u, 6999u, 142u, 231u, 28u,
   39u, 6u, 162u, 171u, 7108u, 4u, 4u, 4u, 7009u, 119u, 6u, 12u, 1u, 36u, 226u, 253u, 4u,
   7104u, 4u, 4u, 4u, 7021u, 144u, 243u, 13u, 116u, 65u, 7170u, 30u, 111u, 4u, 4u, 4u, 7031u,
   75u, 45u, 58u, 49u, 44u, 53u, 7258u, 7131u, 4u, 4u, 4u, 4u, 7016u, 4u, 4u, 114u, 7135u, 4u,
   4u, 4u, 4u, 7010u, 4u, 4u, 104u, 7097u, 21u, 4u, 4u, 4u, 7008u, 4u, 4u, 70u, 4u, 4u, 4u, 4u,
   81u, 4u, 4u, 7023u, 115u, 4u, 4u, 4u, 4u, 7128u, 4u, 4u, 7031u, 101u, 4u, 4u, 4u, 4u, 7120u,
   12u, 4u, 4u, 7119u, 17u, 4u, 4u, 4u, 7128u, 4u, 4u, 7217u, 4u, 4u, 4u, 4u, 7206u, 4u, 7003u,
};

constexpr std::uint16_t kEbcdic838Len[163u] = {
   2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 2u, 2u, 1u, 2u, 1u, 2u, 1u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u,
   2u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 2u, 2u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 2u, 2u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 1u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 1u, 2u, 2u, 2u, 2u, 1u, 2u, 2u, 1u, 1u,
   2u, 2u, 2u, 2u, 1u, 1u, 2u, 2u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
   1u, 1u,
};

constexpr std::uint8_t kEbcdic838Width[163u] = {
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u,
};

// cp 870 EBCDIC (ibm-870_P100-1999.ucm), 203 runs over 256 mapped bytes
constexpr std::uint16_t kEbcdic870Lead[203u] = {
   0u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 4u, 4u, 2u, 4u, 2u, 4u, 2u, 4u, 4u, 2u, 4u, 4u, 4u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u,
   2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u,
   4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u,
   4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u,
};

constexpr std::uint16_t kEbcdic870Trail[203u] = {
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
};

constexpr std::uint32_t kEbcdic870Cp[203u] = {
   0u, 4u, 308u, 293u, 250u, 13u, 48u, 19u, 259u, 4u, 4u, 4u, 4u, 276u, 47u, 249u, 254u, 221u,
   244u, 5u, 229u, 4u, 196u, 4u, 4u, 243u, 26u, 8u, 218u, 4u, 4u, 269u, 4u, 274u, 243u, 250u,
   4u, 289u, 296u, 4u, 267u, 276u, 263u, 12u, 256u, 132u, 4u, 254u, 259u, 68u, 20u, 75u, 64u,
   343u, 89u, 28u, 39u, 6u, 19u, 10u, 390u, 96u, 91u, 264u, 259u, 162u, 7u, 181u, 259u, 113u,
   12u, 1u, 36u, 70u, 97u, 4u, 294u, 4u, 1074u, 1079u, 130u, 20u, 137u, 126u, 275u, 159u, 13u,
   116u, 65u, 1298u, 1019u, 158u, 153u, 326u, 321u, 224u, 7u, 433u, 75u, 45u, 58u, 49u, 44u,
   53u, 1388u, 1261u, 4u, 4u, 4u, 4u, 484u, 37u, 109u, 39u, 184u, 12u, 349u, 139u, 4u, 4u, 4u,
   4u, 416u, 4u, 58u, 337u, 1094u, 1133u, 194u, 269u, 21u, 4u, 4u, 4u, 450u, 37u, 109u, 101u,
   246u, 12u, 758u, 937u, 240u, 51u, 50u, 423u, 430u, 7u, 6u, 7u, 111u, 4u, 58u, 367u, 24u,
   70u, 183u, 115u, 4u, 4u, 4u, 4u, 200u, 142u, 4u, 190u, 195u, 188u, 423u, 101u, 4u, 4u, 4u,
   4u, 400u, 174u, 233u, 210u, 213u, 66u, 381u, 310u, 327u, 4u, 4u, 4u, 364u, 117u, 4u, 252u,
   257u, 250u, 575u, 4u, 4u, 4u, 4u, 428u, 196u, 295u, 272u, 275u, 117u,
};

constexpr std::uint16_t kEbcdic870Len[203u] = {
   2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 2u, 2u, 1u, 2u, 1u, 2u, 1u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u,
   1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u,
   2u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 1u,
};

constexpr std::uint8_t kEbcdic870Width[203u] = {
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
};

// cp 871 EBCDIC (ibm-871_P100-1999.ucm), 191 runs over 256 mapped bytes
constexpr std::uint16_t kEbcdic871Lead[191u] = {
   0u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 4u, 4u, 2u, 4u, 2u, 4u, 2u, 4u, 4u, 2u, 4u, 4u, 4u, 2u, 2u, 2u, 2u,
   2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 4u, 2u, 2u, 4u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u,
   4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 4u,
   2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u,
   2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 4u, 4u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 4u,
   4u, 4u, 4u, 4u, 2u, 4u, 4u,
};

constexpr std::uint16_t kEbcdic871Trail[191u] = {
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u,
};

constexpr std::uint32_t kEbcdic871Cp[191u] = {
   0u, 4u, 308u, 293u, 250u, 13u, 48u, 19u, 259u, 4u, 4u, 4u, 4u, 276u, 47u, 249u, 254u, 221u,
   244u, 5u, 229u, 4u, 196u, 4u, 4u, 243u, 26u, 8u, 218u, 4u, 4u, 269u, 4u, 274u, 243u, 250u,
   4u, 289u, 296u, 4u, 267u, 276u, 263u, 12u, 256u, 132u, 4u, 7u, 6u, 4u, 4u, 20u, 37u, 351u,
   28u, 39u, 6u, 19u, 10u, 390u, 4u, 5u, 10u, 4u, 5u, 25u, 49u, 323u, 12u, 1u, 36u, 310u, 337u,
   4u, 294u, 4u, 7u, 6u, 4u, 4u, 20u, 85u, 243u, 13u, 116u, 65u, 372u, 93u, 4u, 5u, 10u, 4u,
   5u, 72u, 363u, 45u, 346u, 337u, 44u, 53u, 364u, 237u, 4u, 4u, 4u, 4u, 132u, 32u, 181u, 314u,
   259u, 108u, 1u, 139u, 4u, 4u, 4u, 4u, 112u, 32u, 121u, 118u, 181u, 142u, 34u, 130u, 261u,
   4u, 4u, 4u, 80u, 60u, 253u, 314u, 259u, 166u, 23u, 6u, 36u, 27u, 3u, 30u, 12u, 4u, 35u, 95u,
   102u, 13u, 151u, 246u, 78u, 377u, 4u, 4u, 4u, 4u, 200u, 142u, 235u, 232u, 6u, 29u, 311u, 4u,
   4u, 4u, 4u, 206u, 132u, 3u, 12u, 149u, 134u, 327u, 4u, 4u, 4u, 178u, 68u, 235u, 232u, 6u,
   329u, 4u, 4u, 4u, 4u, 246u, 80u, 3u, 115u,
};

constexpr std::uint16_t kEbcdic871Len[191u] = {
   2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 2u, 2u, 1u, 2u, 1u, 2u, 1u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u,
   1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 2u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u,
   2u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u,
   1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u,
   1u, 2u, 2u, 2u, 2u, 1u, 1u, 2u, 2u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 2u, 2u,
   2u, 2u, 2u, 1u, 2u, 2u, 1u,
};

constexpr std::uint8_t kEbcdic871Width[191u] = {
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u,
};

// cp 875 EBCDIC (ibm-875_P100-1995.ucm), 172 runs over 250 mapped bytes, 6 unmapped
constexpr std::uint16_t kEbcdic875Lead[172u] = {
   0u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 4u, 4u, 2u, 4u, 2u, 4u, 2u, 4u, 4u, 2u, 4u, 4u, 4u, 2u, 2u, 2u, 4u,
   4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 4u, 4u, 4u, 4u, 2u, 4u, 4u, 4u, 2u, 4u, 4u, 4u, 4u, 2u, 4u, 4u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 4u, 4u, 2u, 2u, 4u, 4u, 4u, 4u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 4u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 4u,
   2u, 6u, 4u, 4u, 4u, 4u, 4u, 4u, 2u, 6u, 2u,
};

constexpr std::uint16_t kEbcdic875Trail[172u] = {
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
};

constexpr std::uint32_t kEbcdic875Cp[172u] = {
   0u, 4u, 308u, 293u, 250u, 13u, 48u, 19u, 259u, 4u, 4u, 4u, 4u, 276u, 47u, 249u, 254u, 221u,
   244u, 5u, 229u, 4u, 196u, 4u, 4u, 243u, 26u, 8u, 218u, 4u, 4u, 269u, 4u, 274u, 243u, 250u,
   4u, 289u, 296u, 4u, 267u, 276u, 263u, 12u, 1762u, 4u, 4u, 4u, 4u, 1659u, 89u, 28u, 39u, 6u,
   19u, 10u, 1768u, 4u, 4u, 4u, 6u, 1675u, 113u, 12u, 1u, 36u, 70u, 97u, 4u, 1770u, 4u, 4u, 4u,
   1627u, 159u, 13u, 116u, 65u, 212u, 1468u, 4u, 1487u, 1492u, 4u, 4u, 1627u, 75u, 45u, 58u,
   49u, 44u, 53u, 1734u, 1607u, 4u, 4u, 4u, 4u, 1680u, 4u, 4u, 1545u, 139u, 4u, 4u, 4u, 4u,
   1674u, 4u, 4u, 1549u, 107u, 21u, 4u, 4u, 4u, 1672u, 4u, 4u, 4u, 1599u, 1554u, 4u, 56u, 53u,
   58u, 1u, 6u, 23u, 4u, 4u, 4u, 1689u, 115u, 4u, 4u, 4u, 4u, 200u, 1592u, 113u, 64u, 14544u,
   5u, 16175u, 101u, 4u, 4u, 4u, 4u, 190u, 24u, 1428u, 14628u, 16101u, 147u, 17u, 4u, 4u, 4u,
   178u, 21u, 8u, 245u, 4u, 4u, 4u, 4u, 246u, 19u, 36u, 55u,
};

constexpr std::uint16_t kEbcdic875Len[172u] = {
   2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 2u, 2u, 1u, 2u, 1u, 2u, 1u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 2u,
   2u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 2u, 2u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 2u, 2u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 2u, 2u, 1u, 1u, 2u, 2u, 2u, 2u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u,
   1u, 2u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u,
};

constexpr std::uint8_t kEbcdic875Width[172u] = {
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
};

// cp 1047 EBCDIC (ibm-1047_P100-1995.ucm), 191 runs over 256 mapped bytes
constexpr std::uint16_t kEbcdic1047Lead[191u] = {
   0u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 4u, 4u, 2u, 4u, 2u, 4u, 2u, 4u, 4u, 2u, 4u, 4u, 4u, 2u, 2u, 2u, 2u,
   2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 4u, 2u, 2u, 4u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u,
   2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 4u, 4u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 4u,
   4u, 4u, 4u, 4u, 2u, 4u, 4u,
};

constexpr std::uint16_t kEbcdic1047Trail[191u] = {
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u,
};

constexpr std::uint32_t kEbcdic1047Cp[191u] = {
   0u, 4u, 308u, 293u, 250u, 13u, 48u, 19u, 259u, 4u, 4u, 4u, 4u, 276u, 47u, 249u, 254u, 221u,
   244u, 5u, 229u, 4u, 196u, 4u, 4u, 243u, 26u, 8u, 218u, 4u, 4u, 269u, 4u, 274u, 243u, 250u,
   4u, 289u, 296u, 4u, 267u, 276u, 263u, 12u, 256u, 132u, 4u, 7u, 6u, 4u, 4u, 20u, 157u, 231u,
   28u, 39u, 6u, 162u, 171u, 390u, 4u, 5u, 10u, 4u, 5u, 25u, 379u, 6u, 12u, 1u, 36u, 70u, 97u,
   4u, 294u, 4u, 7u, 6u, 4u, 4u, 20u, 85u, 243u, 13u, 116u, 65u, 372u, 93u, 4u, 5u, 10u, 4u,
   5u, 215u, 75u, 45u, 58u, 49u, 44u, 53u, 364u, 237u, 4u, 4u, 4u, 4u, 132u, 32u, 106u, 26u,
   151u, 1u, 139u, 4u, 4u, 4u, 4u, 112u, 32u, 88u, 91u, 28u, 67u, 34u, 109u, 21u, 4u, 4u, 4u,
   80u, 60u, 34u, 233u, 262u, 95u, 3u, 17u, 4u, 36u, 27u, 3u, 30u, 12u, 4u, 62u, 105u, 14u,
   163u, 174u, 70u, 183u, 115u, 4u, 4u, 4u, 4u, 200u, 142u, 4u, 7u, 6u, 239u, 101u, 4u, 4u, 4u,
   4u, 206u, 132u, 3u, 12u, 325u, 310u, 327u, 4u, 4u, 4u, 178u, 68u, 4u, 7u, 6u, 329u, 4u, 4u,
   4u, 4u, 246u, 80u, 3u, 115u,
};

constexpr std::uint16_t kEbcdic1047Len[191u] = {
   2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 2u, 2u, 1u, 2u, 1u, 2u, 1u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u,
   1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 2u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u,
   1u, 2u, 2u, 2u, 2u, 1u, 1u, 2u, 2u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 2u, 2u,
   2u, 2u, 2u, 1u, 2u, 2u, 1u,
};

constexpr std::uint8_t kEbcdic1047Width[191u] = {
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u,
};

// cp 1140 EBCDIC (ibm-1140_P100-1997.ucm), 190 runs over 256 mapped bytes
constexpr std::uint16_t kEbcdic1140Lead[190u] = {
   0u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 4u, 4u, 2u, 4u, 2u, 4u, 2u, 4u, 4u, 2u, 4u, 4u, 4u, 2u, 2u, 2u, 2u,
   2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 4u, 2u, 2u, 4u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u,
   2u, 4u, 4u, 4u, 4u, 2u, 2u, 4u, 4u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 4u, 4u,
   4u, 4u, 4u, 2u, 4u, 4u,
};

constexpr std::uint16_t kEbcdic1140Trail[190u] = {
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u,
};

constexpr std::uint32_t kEbcdic1140Cp[190u] = {
   0u, 4u, 308u, 293u, 250u, 13u, 48u, 19u, 259u, 4u, 4u, 4u, 4u, 276u, 47u, 249u, 254u, 221u,
   244u, 5u, 229u, 4u, 196u, 4u, 4u, 243u, 26u, 8u, 218u, 4u, 4u, 269u, 4u, 274u, 243u, 250u,
   4u, 289u, 296u, 4u, 267u, 276u, 263u, 12u, 256u, 132u, 4u, 7u, 6u, 4u, 4u, 20u, 157u, 231u,
   28u, 39u, 6u, 162u, 171u, 390u, 4u, 5u, 10u, 4u, 5u, 25u, 379u, 6u, 12u, 1u, 36u, 226u,
   253u, 4u, 294u, 4u, 7u, 6u, 4u, 4u, 20u, 85u, 243u, 13u, 116u, 65u, 372u, 93u, 4u, 5u, 10u,
   4u, 5u, 215u, 75u, 45u, 58u, 49u, 44u, 53u, 364u, 237u, 4u, 4u, 4u, 4u, 132u, 32u, 106u,
   26u, 151u, 1u, 139u, 4u, 4u, 4u, 4u, 112u, 32u, 88u, 91u, 28u, 16332u, 16365u, 109u, 21u,
   4u, 4u, 4u, 80u, 60u, 34u, 26u, 93u, 159u, 138u, 4u, 36u, 27u, 3u, 30u, 12u, 4u, 197u, 4u,
   164u, 13u, 24u, 70u, 183u, 115u, 4u, 4u, 4u, 4u, 200u, 142u, 4u, 7u, 6u, 239u, 101u, 4u, 4u,
   4u, 4u, 206u, 132u, 3u, 12u, 325u, 310u, 327u, 4u, 4u, 4u, 178u, 68u, 4u, 7u, 6u, 329u, 4u,
   4u, 4u, 4u, 246u, 80u, 3u, 115u,
};

constexpr std::uint16_t kEbcdic1140Len[190u] = {
   2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 2u, 2u, 1u, 2u, 1u, 2u, 1u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u,
   1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 2u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u,
   2u, 2u, 2u, 2u, 1u, 1u, 2u, 2u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 2u, 2u, 2u,
   2u, 2u, 1u, 2u, 2u, 1u,
};

constexpr std::uint8_t kEbcdic1140Width[190u] = {
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u,
};

// cp 1141 EBCDIC (ibm-1141_P100-1997.ucm), 191 runs over 256 mapped bytes
constexpr std::uint16_t kEbcdic1141Lead[191u] = {
   0u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 4u, 4u, 2u, 4u, 2u, 4u, 2u, 4u, 4u, 2u, 4u, 4u, 4u, 2u, 2u, 2u, 2u,
   2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 4u, 2u, 2u, 4u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 4u, 2u, 2u,
   2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u, 2u,
   4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 4u, 4u,
   4u, 4u, 4u, 2u, 2u, 2u, 4u,
};

constexpr std::uint16_t kEbcdic1141Trail[191u] = {
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u,
};

constexpr std::uint32_t kEbcdic1141Cp[191u] = {
   0u, 4u, 308u, 293u, 250u, 13u, 48u, 19u, 259u, 4u, 4u, 4u, 4u, 276u, 47u, 249u, 254u, 221u,
   244u, 5u, 229u, 4u, 196u, 4u, 4u, 243u, 26u, 8u, 218u, 4u, 4u, 269u, 4u, 274u, 243u, 250u,
   4u, 289u, 296u, 4u, 267u, 276u, 263u, 12u, 256u, 132u, 205u, 202u, 6u, 4u, 4u, 20u, 89u,
   299u, 28u, 39u, 6u, 19u, 10u, 390u, 4u, 5u, 10u, 4u, 5u, 219u, 188u, 367u, 12u, 1u, 36u,
   70u, 97u, 4u, 294u, 205u, 202u, 6u, 4u, 4u, 20u, 74u, 403u, 13u, 116u, 65u, 372u, 93u, 4u,
   5u, 10u, 4u, 5u, 215u, 75u, 45u, 264u, 255u, 44u, 53u, 364u, 237u, 4u, 4u, 4u, 4u, 132u,
   32u, 106u, 26u, 151u, 1u, 139u, 4u, 4u, 4u, 4u, 112u, 32u, 88u, 91u, 28u, 16332u, 16365u,
   84u, 215u, 4u, 4u, 4u, 80u, 60u, 34u, 26u, 93u, 23u, 6u, 36u, 27u, 209u, 236u, 12u, 4u, 35u,
   95u, 102u, 13u, 24u, 70u, 26u, 325u, 4u, 4u, 4u, 4u, 200u, 142u, 155u, 152u, 6u, 14u, 355u,
   4u, 4u, 4u, 4u, 206u, 132u, 251u, 248u, 12u, 81u, 66u, 327u, 4u, 4u, 4u, 178u, 68u, 239u,
   236u, 6u, 329u, 4u, 4u, 4u, 4u, 246u, 80u, 251u, 248u, 115u,
};

constexpr std::uint16_t kEbcdic1141Len[191u] = {
   2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 2u, 2u, 1u, 2u, 1u, 2u, 1u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u,
   1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 2u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 1u,
   1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u,
   2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 2u, 2u, 2u,
   2u, 2u, 1u, 1u, 1u, 2u, 1u,
};

constexpr std::uint8_t kEbcdic1141Width[191u] = {
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u,
};

// cp 1142 EBCDIC (ibm-1142_P100-1997.ucm), 190 runs over 256 mapped bytes
constexpr std::uint16_t kEbcdic1142Lead[190u] = {
   0u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 4u, 4u, 2u, 4u, 2u, 4u, 2u, 4u, 4u, 2u, 4u, 4u, 4u, 2u, 2u, 2u, 2u,
   2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 4u, 2u, 2u, 4u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 4u, 2u, 2u,
   2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u, 2u,
   4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 4u, 4u,
   4u, 4u, 4u, 2u, 4u, 4u,
};

constexpr std::uint16_t kEbcdic1142Trail[190u] = {
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u,
};

constexpr std::uint32_t kEbcdic1142Cp[190u] = {
   0u, 4u, 308u, 293u, 250u, 13u, 48u, 19u, 259u, 4u, 4u, 4u, 4u, 276u, 47u, 249u, 254u, 221u,
   244u, 5u, 229u, 4u, 196u, 4u, 4u, 243u, 26u, 8u, 218u, 4u, 4u, 269u, 4u, 274u, 243u, 250u,
   4u, 289u, 296u, 4u, 267u, 276u, 263u, 12u, 256u, 132u, 4u, 7u, 6u, 203u, 212u, 20u, 411u,
   22u, 28u, 39u, 6u, 19u, 10u, 390u, 4u, 5u, 10u, 4u, 5u, 25u, 16282u, 16333u, 309u, 1u, 36u,
   70u, 97u, 4u, 294u, 4u, 7u, 6u, 317u, 326u, 20u, 78u, 407u, 13u, 116u, 65u, 208u, 70u, 4u,
   5u, 10u, 4u, 5u, 215u, 75u, 280u, 36u, 353u, 44u, 53u, 60u, 66u, 4u, 4u, 4u, 4u, 132u, 32u,
   106u, 26u, 151u, 1u, 139u, 4u, 4u, 4u, 4u, 112u, 32u, 125u, 122u, 185u, 4u, 176u, 142u,
   273u, 4u, 4u, 4u, 80u, 60u, 34u, 26u, 93u, 23u, 6u, 36u, 27u, 3u, 30u, 12u, 4u, 35u, 95u,
   102u, 13u, 24u, 70u, 30u, 329u, 4u, 4u, 4u, 4u, 200u, 142u, 4u, 7u, 6u, 31u, 309u, 4u, 4u,
   4u, 4u, 206u, 132u, 249u, 246u, 12u, 325u, 310u, 327u, 4u, 4u, 4u, 178u, 68u, 4u, 7u, 6u,
   329u, 4u, 4u, 4u, 4u, 246u, 80u, 3u, 115u,
};

constexpr std::uint16_t kEbcdic1142Len[190u] = {
   2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 2u, 2u, 1u, 2u, 1u, 2u, 1u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u,
   1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 2u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 1u,
   1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u,
   2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 2u, 2u, 2u,
   2u, 2u, 1u, 2u, 2u, 1u,
};

constexpr std::uint8_t kEbcdic1142Width[190u] = {
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u,
};

// cp 1143 EBCDIC (ibm-1143_P100-1997.ucm), 190 runs over 256 mapped bytes
constexpr std::uint16_t kEbcdic1143Lead[190u] = {
   0u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 4u, 4u, 2u, 4u, 2u, 4u, 2u, 4u, 4u, 2u, 4u, 4u, 4u, 2u, 2u, 2u, 2u,
   2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 4u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 2u, 4u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 4u, 2u, 2u,
   2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u, 2u,
   4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 4u, 4u,
   4u, 4u, 4u, 2u, 4u, 4u,
};

constexpr std::uint16_t kEbcdic1143Trail[190u] = {
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u,
};

constexpr std::uint32_t kEbcdic1143Cp[190u] = {
   0u, 4u, 308u, 293u, 250u, 13u, 48u, 19u, 259u, 4u, 4u, 4u, 4u, 276u, 47u, 249u, 254u, 221u,
   244u, 5u, 229u, 4u, 196u, 4u, 4u, 243u, 26u, 8u, 218u, 4u, 4u, 269u, 4u, 274u, 243u, 250u,
   4u, 289u, 296u, 4u, 267u, 276u, 263u, 12u, 256u, 132u, 205u, 202u, 6u, 203u, 212u, 20u,
   147u, 241u, 28u, 39u, 6u, 19u, 10u, 116u, 276u, 3u, 10u, 4u, 5u, 25u, 16282u, 16333u, 309u,
   1u, 36u, 70u, 97u, 4u, 294u, 317u, 314u, 6u, 317u, 326u, 20u, 74u, 403u, 13u, 116u, 65u,
   372u, 311u, 220u, 3u, 10u, 4u, 5u, 58u, 349u, 276u, 36u, 349u, 44u, 53u, 364u, 237u, 4u, 4u,
   4u, 4u, 132u, 32u, 106u, 26u, 151u, 1u, 139u, 4u, 4u, 4u, 4u, 112u, 32u, 88u, 91u, 28u,
   209u, 176u, 142u, 273u, 4u, 4u, 4u, 80u, 60u, 34u, 26u, 93u, 23u, 6u, 36u, 27u, 155u, 182u,
   12u, 4u, 35u, 95u, 102u, 13u, 24u, 70u, 26u, 325u, 4u, 4u, 4u, 4u, 200u, 142u, 155u, 152u,
   6u, 31u, 309u, 4u, 4u, 4u, 4u, 206u, 132u, 249u, 246u, 12u, 107u, 92u, 327u, 4u, 4u, 4u,
   178u, 68u, 295u, 292u, 6u, 329u, 4u, 4u, 4u, 4u, 246u, 80u, 3u, 115u,
};

constexpr std::uint16_t kEbcdic1143Len[190u] = {
   2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 2u, 2u, 1u, 2u, 1u, 2u, 1u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u,
   1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 1u, 2u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 1u,
   1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u,
   2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 2u, 2u, 2u,
   2u, 2u, 1u, 2u, 2u, 1u,
};

constexpr std::uint8_t kEbcdic1143Width[190u] = {
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u,
};

// cp 1144 EBCDIC (ibm-1144_P100-1997.ucm), 193 runs over 256 mapped bytes
constexpr std::uint16_t kEbcdic1144Lead[193u] = {
   0u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 4u, 4u, 2u, 4u, 2u, 4u, 2u, 4u, 4u, 2u, 4u, 4u, 4u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 4u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 4u, 2u, 2u,
   4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u,
   4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u,
   2u, 4u, 4u, 4u, 4u, 4u, 2u, 4u, 4u,
};

constexpr std::uint16_t kEbcdic1144Trail[193u] = {
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
};

constexpr std::uint32_t kEbcdic1144Cp[193u] = {
   0u, 4u, 308u, 293u, 250u, 13u, 48u, 19u, 259u, 4u, 4u, 4u, 4u, 276u, 47u, 249u, 254u, 221u,
   244u, 5u, 229u, 4u, 196u, 4u, 4u, 243u, 26u, 8u, 218u, 4u, 4u, 269u, 4u, 274u, 243u, 250u,
   4u, 289u, 296u, 4u, 267u, 276u, 263u, 12u, 256u, 132u, 4u, 209u, 204u, 4u, 4u, 273u, 298u,
   129u, 259u, 28u, 39u, 6u, 19u, 10u, 110u, 282u, 217u, 224u, 4u, 225u, 194u, 20u, 393u, 12u,
   1u, 36u, 70u, 97u, 4u, 294u, 4u, 7u, 6u, 4u, 4u, 20u, 66u, 395u, 13u, 116u, 65u, 372u, 93u,
   4u, 5u, 10u, 4u, 5u, 90u, 381u, 210u, 8u, 255u, 44u, 53u, 364u, 237u, 4u, 4u, 4u, 4u, 132u,
   32u, 106u, 26u, 151u, 171u, 30u, 4u, 4u, 4u, 4u, 112u, 32u, 88u, 91u, 28u, 16332u, 16365u,
   110u, 241u, 4u, 4u, 4u, 80u, 60u, 34u, 26u, 93u, 23u, 253u, 260u, 36u, 27u, 209u, 236u, 12u,
   4u, 35u, 95u, 102u, 13u, 24u, 70u, 18u, 317u, 4u, 4u, 4u, 4u, 200u, 142u, 4u, 159u, 154u,
   4u, 25u, 315u, 4u, 4u, 4u, 4u, 206u, 132u, 309u, 308u, 10u, 47u, 32u, 327u, 4u, 4u, 4u,
   178u, 68u, 4u, 7u, 6u, 329u, 4u, 4u, 4u, 4u, 246u, 80u, 3u, 115u,
};

constexpr std::uint16_t kEbcdic1144Len[193u] = {
   2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 2u, 2u, 1u, 2u, 1u, 2u, 1u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 2u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u,
   2u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u,
   2u, 2u, 2u, 2u, 2u, 1u, 2u, 2u, 1u,
};

constexpr std::uint8_t kEbcdic1144Width[193u] = {
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
};

// cp 1145 EBCDIC (ibm-1145_P100-1997.ucm), 189 runs over 256 mapped bytes
constexpr std::uint16_t kEbcdic1145Lead[189u] = {
   0u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 4u, 4u, 2u, 4u, 2u, 4u, 2u, 4u, 4u, 2u, 4u, 4u, 4u, 2u, 2u, 2u, 2u,
   2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 4u, 2u, 2u, 4u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 4u, 2u, 2u,
   2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u, 2u,
   4u, 4u, 4u, 4u, 2u, 2u, 4u, 4u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 4u, 4u, 4u,
   4u, 4u, 2u, 4u, 4u,
};

constexpr std::uint16_t kEbcdic1145Trail[189u] = {
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u,
};

constexpr std::uint32_t kEbcdic1145Cp[189u] = {
   0u, 4u, 308u, 293u, 250u, 13u, 48u, 19u, 259u, 4u, 4u, 4u, 4u, 276u, 47u, 249u, 254u, 221u,
   244u, 5u, 229u, 4u, 196u, 4u, 4u, 243u, 26u, 8u, 218u, 4u, 4u, 269u, 4u, 274u, 243u, 250u,
   4u, 289u, 296u, 4u, 267u, 276u, 263u, 12u, 256u, 132u, 4u, 7u, 6u, 4u, 4u, 129u, 149u, 89u,
   28u, 39u, 6u, 162u, 171u, 390u, 4u, 5u, 10u, 4u, 5u, 25u, 259u, 113u, 12u, 1u, 36u, 226u,
   253u, 4u, 294u, 4u, 7u, 6u, 4u, 4u, 327u, 412u, 393u, 13u, 116u, 65u, 372u, 93u, 4u, 5u,
   10u, 4u, 5u, 215u, 75u, 302u, 289u, 49u, 44u, 53u, 364u, 237u, 4u, 4u, 4u, 4u, 132u, 32u,
   106u, 26u, 151u, 1u, 139u, 4u, 4u, 4u, 4u, 112u, 32u, 88u, 91u, 28u, 16332u, 16365u, 25u,
   105u, 4u, 4u, 4u, 80u, 60u, 34u, 26u, 93u, 23u, 6u, 36u, 27u, 3u, 30u, 12u, 4u, 191u, 121u,
   284u, 97u, 108u, 70u, 183u, 115u, 4u, 4u, 4u, 4u, 200u, 142u, 4u, 7u, 6u, 239u, 101u, 4u,
   4u, 4u, 4u, 206u, 132u, 3u, 12u, 325u, 310u, 327u, 4u, 4u, 4u, 178u, 68u, 4u, 7u, 6u, 329u,
   4u, 4u, 4u, 4u, 246u, 80u, 3u, 115u,
};

constexpr std::uint16_t kEbcdic1145Len[189u] = {
   2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 2u, 2u, 1u, 2u, 1u, 2u, 1u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u,
   1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 2u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 1u,
   1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u,
   2u, 2u, 2u, 1u, 1u, 2u, 2u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 2u, 2u, 2u, 2u,
   2u, 1u, 2u, 2u, 1u,
};

constexpr std::uint8_t kEbcdic1145Width[189u] = {
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u,
};

// cp 1146 EBCDIC (ibm-1146_P100-1997.ucm), 190 runs over 256 mapped bytes
constexpr std::uint16_t kEbcdic1146Lead[190u] = {
   0u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 4u, 4u, 2u, 4u, 2u, 4u, 2u, 4u, 4u, 2u, 4u, 4u, 4u, 2u, 2u, 2u, 2u,
   2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 4u, 2u, 2u, 4u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u,
   2u, 4u, 4u, 4u, 4u, 2u, 2u, 4u, 4u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 4u, 4u,
   4u, 4u, 4u, 2u, 4u, 4u,
};

constexpr std::uint16_t kEbcdic1146Trail[190u] = {
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u,
};

constexpr std::uint32_t kEbcdic1146Cp[190u] = {
   0u, 4u, 308u, 293u, 250u, 13u, 48u, 19u, 259u, 4u, 4u, 4u, 4u, 276u, 47u, 249u, 254u, 221u,
   244u, 5u, 229u, 4u, 196u, 4u, 4u, 243u, 26u, 8u, 218u, 4u, 4u, 269u, 4u, 274u, 243u, 250u,
   4u, 289u, 296u, 4u, 267u, 276u, 263u, 12u, 256u, 132u, 4u, 7u, 6u, 4u, 4u, 20u, 409u, 20u,
   28u, 39u, 6u, 162u, 171u, 390u, 4u, 5u, 10u, 4u, 5u, 25u, 379u, 260u, 241u, 1u, 36u, 226u,
   253u, 4u, 294u, 4u, 7u, 6u, 4u, 4u, 20u, 85u, 243u, 13u, 116u, 65u, 372u, 93u, 4u, 5u, 10u,
   4u, 5u, 215u, 75u, 45u, 58u, 49u, 44u, 53u, 364u, 237u, 4u, 4u, 4u, 4u, 132u, 32u, 106u,
   26u, 151u, 1u, 139u, 4u, 4u, 4u, 4u, 112u, 32u, 88u, 91u, 28u, 16332u, 16365u, 11u, 119u,
   4u, 4u, 4u, 80u, 60u, 34u, 26u, 93u, 23u, 141u, 148u, 36u, 27u, 3u, 30u, 12u, 4u, 191u, 1u,
   66u, 84u, 24u, 70u, 183u, 115u, 4u, 4u, 4u, 4u, 200u, 142u, 4u, 7u, 6u, 239u, 101u, 4u, 4u,
   4u, 4u, 206u, 132u, 3u, 12u, 325u, 310u, 327u, 4u, 4u, 4u, 178u, 68u, 4u, 7u, 6u, 329u, 4u,
   4u, 4u, 4u, 246u, 80u, 3u, 115u,
};

constexpr std::uint16_t kEbcdic1146Len[190u] = {
   2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 2u, 2u, 1u, 2u, 1u, 2u, 1u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u,
   1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 2u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u,
   2u, 2u, 2u, 2u, 1u, 1u, 2u, 2u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 2u, 2u, 2u,
   2u, 2u, 1u, 2u, 2u, 1u,
};

constexpr std::uint8_t kEbcdic1146Width[190u] = {
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u,
};

// cp 1147 EBCDIC (ibm-1147_P100-1997.ucm), 192 runs over 256 mapped bytes
constexpr std::uint16_t kEbcdic1147Lead[192u] = {
   0u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 4u, 4u, 2u, 4u, 2u, 4u, 2u, 4u, 4u, 2u, 4u, 4u, 4u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 4u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 4u, 2u, 2u,
   4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u,
   4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u,
   2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u,
   4u, 4u, 4u, 4u, 4u, 2u, 4u, 4u,
};

constexpr std::uint16_t kEbcdic1147Trail[192u] = {
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
};

constexpr std::uint32_t kEbcdic1147Cp[192u] = {
   0u, 4u, 308u, 293u, 250u, 13u, 48u, 19u, 259u, 4u, 4u, 4u, 4u, 276u, 47u, 249u, 254u, 221u,
   244u, 5u, 229u, 4u, 196u, 4u, 4u, 243u, 26u, 8u, 218u, 4u, 4u, 269u, 4u, 274u, 243u, 250u,
   4u, 289u, 296u, 4u, 267u, 276u, 263u, 12u, 256u, 132u, 4u, 327u, 322u, 4u, 4u, 273u, 298u,
   129u, 259u, 28u, 39u, 6u, 19u, 10u, 170u, 222u, 217u, 224u, 4u, 5u, 25u, 111u, 261u, 12u,
   1u, 36u, 70u, 97u, 4u, 294u, 4u, 7u, 6u, 4u, 4u, 20u, 80u, 409u, 13u, 116u, 65u, 372u, 93u,
   4u, 5u, 10u, 4u, 5u, 45u, 245u, 210u, 122u, 369u, 44u, 53u, 364u, 237u, 4u, 4u, 4u, 4u,
   132u, 32u, 106u, 26u, 151u, 171u, 30u, 4u, 4u, 4u, 4u, 112u, 32u, 88u, 91u, 28u, 16332u,
   16535u, 144u, 105u, 4u, 4u, 4u, 80u, 60u, 34u, 26u, 93u, 23u, 253u, 260u, 36u, 27u, 151u,
   178u, 12u, 4u, 35u, 95u, 102u, 97u, 108u, 70u, 36u, 335u, 4u, 4u, 4u, 4u, 200u, 142u, 4u,
   7u, 6u, 25u, 315u, 4u, 4u, 4u, 4u, 206u, 132u, 169u, 168u, 10u, 47u, 32u, 327u, 4u, 4u, 4u,
   178u, 68u, 4u, 7u, 6u, 329u, 4u, 4u, 4u, 4u, 246u, 80u, 3u, 115u,
};

constexpr std::uint16_t kEbcdic1147Len[192u] = {
   2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 2u, 2u, 1u, 2u, 1u, 2u, 1u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 2u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u,
   2u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u,
   1u, 2u, 2u, 2u, 2u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 2u,
   2u, 2u, 2u, 2u, 1u, 2u, 2u, 1u,
};

constexpr std::uint8_t kEbcdic1147Width[192u] = {
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
};

// cp 1148 EBCDIC (ibm-1148_P100-1997.ucm), 189 runs over 256 mapped bytes
constexpr std::uint16_t kEbcdic1148Lead[189u] = {
   0u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 4u, 4u, 2u, 4u, 2u, 4u, 2u, 4u, 4u, 2u, 4u, 4u, 4u, 2u, 2u, 2u, 2u,
   2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 4u, 2u, 2u, 4u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 4u, 2u, 2u,
   2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u, 2u, 2u,
   4u, 4u, 4u, 4u, 2u, 2u, 4u, 4u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 4u, 4u, 4u,
   4u, 4u, 2u, 4u, 4u,
};

constexpr std::uint16_t kEbcdic1148Trail[189u] = {
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u,
};

constexpr std::uint32_t kEbcdic1148Cp[189u] = {
   0u, 4u, 308u, 293u, 250u, 13u, 48u, 19u, 259u, 4u, 4u, 4u, 4u, 276u, 47u, 249u, 254u, 221u,
   244u, 5u, 229u, 4u, 196u, 4u, 4u, 243u, 26u, 8u, 218u, 4u, 4u, 269u, 4u, 274u, 243u, 250u,
   4u, 289u, 296u, 4u, 267u, 276u, 263u, 12u, 256u, 132u, 4u, 7u, 6u, 4u, 4u, 20u, 299u, 89u,
   28u, 39u, 6u, 19u, 10u, 390u, 4u, 5u, 10u, 4u, 5u, 25u, 259u, 113u, 12u, 1u, 36u, 70u, 97u,
   4u, 294u, 4u, 7u, 6u, 4u, 4u, 20u, 85u, 243u, 13u, 116u, 65u, 372u, 93u, 4u, 5u, 10u, 4u,
   5u, 215u, 75u, 45u, 58u, 49u, 44u, 53u, 364u, 237u, 4u, 4u, 4u, 4u, 132u, 32u, 106u, 26u,
   151u, 1u, 139u, 4u, 4u, 4u, 4u, 112u, 32u, 88u, 91u, 28u, 16332u, 16365u, 109u, 21u, 4u, 4u,
   4u, 80u, 60u, 34u, 26u, 93u, 23u, 6u, 36u, 27u, 3u, 30u, 12u, 4u, 35u, 95u, 102u, 13u, 24u,
   70u, 183u, 115u, 4u, 4u, 4u, 4u, 200u, 142u, 4u, 7u, 6u, 239u, 101u, 4u, 4u, 4u, 4u, 206u,
   132u, 3u, 12u, 325u, 310u, 327u, 4u, 4u, 4u, 178u, 68u, 4u, 7u, 6u, 329u, 4u, 4u, 4u, 4u,
   246u, 80u, 3u, 115u,
};

constexpr std::uint16_t kEbcdic1148Len[189u] = {
   2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 2u, 2u, 1u, 2u, 1u, 2u, 1u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u,
   1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 2u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 1u,
   1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u,
   2u, 2u, 2u, 1u, 1u, 2u, 2u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 2u, 2u, 2u, 2u,
   2u, 1u, 2u, 2u, 1u,
};

constexpr std::uint8_t kEbcdic1148Width[189u] = {
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u,
};

// cp 1149 EBCDIC (ibm-1149_P100-1997.ucm), 191 runs over 256 mapped bytes
constexpr std::uint16_t kEbcdic1149Lead[191u] = {
   0u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 4u,
   4u, 4u, 2u, 2u, 2u, 2u, 4u, 4u, 2u, 4u, 2u, 4u, 2u, 4u, 4u, 2u, 4u, 4u, 4u, 2u, 2u, 2u, 2u,
   2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 2u, 4u, 2u, 2u, 4u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u,
   4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 4u,
   2u, 2u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 4u,
   2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 4u, 4u, 2u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 4u,
   4u, 4u, 4u, 4u, 2u, 4u, 4u,
};

constexpr std::uint16_t kEbcdic1149Trail[191u] = {
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u,
};

constexpr std::uint32_t kEbcdic1149Cp[191u] = {
   0u, 4u, 308u, 293u, 250u, 13u, 48u, 19u, 259u, 4u, 4u, 4u, 4u, 276u, 47u, 249u, 254u, 221u,
   244u, 5u, 229u, 4u, 196u, 4u, 4u, 243u, 26u, 8u, 218u, 4u, 4u, 269u, 4u, 274u, 243u, 250u,
   4u, 289u, 296u, 4u, 267u, 276u, 263u, 12u, 256u, 132u, 4u, 7u, 6u, 4u, 4u, 20u, 37u, 351u,
   28u, 39u, 6u, 19u, 10u, 390u, 4u, 5u, 10u, 4u, 5u, 25u, 49u, 323u, 12u, 1u, 36u, 310u, 337u,
   4u, 294u, 4u, 7u, 6u, 4u, 4u, 20u, 85u, 243u, 13u, 116u, 65u, 372u, 93u, 4u, 5u, 10u, 4u,
   5u, 72u, 363u, 45u, 346u, 337u, 44u, 53u, 364u, 237u, 4u, 4u, 4u, 4u, 132u, 32u, 181u, 314u,
   259u, 108u, 1u, 139u, 4u, 4u, 4u, 4u, 112u, 32u, 121u, 118u, 181u, 16542u, 16365u, 130u,
   261u, 4u, 4u, 4u, 80u, 60u, 253u, 314u, 259u, 166u, 23u, 6u, 36u, 27u, 3u, 30u, 12u, 4u,
   35u, 95u, 102u, 13u, 151u, 246u, 78u, 377u, 4u, 4u, 4u, 4u, 200u, 142u, 235u, 232u, 6u, 29u,
   311u, 4u, 4u, 4u, 4u, 206u, 132u, 3u, 12u, 149u, 134u, 327u, 4u, 4u, 4u, 178u, 68u, 235u,
   232u, 6u, 329u, 4u, 4u, 4u, 4u, 246u, 80u, 3u, 115u,
};

constexpr std::uint16_t kEbcdic1149Len[191u] = {
   2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 1u, 1u, 2u, 2u, 1u, 2u, 1u, 2u, 1u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u,
   1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 2u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u,
   2u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 1u,
   1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 2u, 1u,
   1u, 2u, 2u, 2u, 2u, 1u, 1u, 2u, 2u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 2u, 2u,
   2u, 2u, 2u, 1u, 2u, 2u, 1u,
};

constexpr std::uint8_t kEbcdic1149Width[191u] = {
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u,
};

// cp 57002 ISCII (.NET byte-plane, 129 runs over 242 mapped bytes, 14 unmapped slots)
constexpr std::uint16_t kIscii57002Lead[129u] = {
   0u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 6u, 4u, 2u, 4u, 4u, 4u, 2u, 4u, 2u, 2u, 4u, 2u,
   2u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 4u, 4u, 4u, 4u, 6u, 4u, 4u,
   4u, 4u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 14u, 4u, 4u, 4u, 4u,
};

constexpr std::uint16_t kIscii57002Trail[129u] = {
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
};

constexpr std::uint32_t kIscii57002Cp[129u] = {
   0u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4294u, 4u, 4u, 4u, 4u, 4u, 6u, 4u, 5u, 10u, 4u,
   5u, 8u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 96u, 93u, 4u, 4u, 4u, 4u, 12u,
   4u, 4u, 8u, 4u, 5u, 10u, 4u, 5u, 8u, 11648u, 11601u, 4u, 4u, 4u, 4u, 4u,
};

constexpr std::uint16_t kIscii57002Len[129u] = {
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 1u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 2u, 1u, 1u, 2u, 1u, 1u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u,
};

constexpr std::uint8_t kIscii57002Width[129u] = {
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
};

// cp 57003 ISCII (.NET byte-plane, 131 runs over 242 mapped bytes, 14 unmapped slots)
constexpr std::uint16_t kIscii57003Lead[131u] = {
   0u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 6u, 4u, 2u, 4u, 4u, 4u, 2u, 2u, 4u, 2u, 2u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u,
   6u, 4u, 4u, 4u, 2u, 4u, 2u, 2u, 4u, 4u, 2u, 14u, 4u, 4u, 4u, 4u,
};

constexpr std::uint16_t kIscii57003Trail[131u] = {
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
};

constexpr std::uint32_t kIscii57003Cp[131u] = {
   0u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4550u, 4u, 4u, 4u, 4u, 4u, 8u, 0u, 2u, 6u, 0u,
   2u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 0u, 4u, 4u, 4u, 98u, 93u, 0u, 4u, 0u, 0u, 11u,
   20u, 4u, 12u, 4u, 4u, 10u, 0u, 2u, 6u, 0u, 2u, 11394u, 16317u, 4976u, 4u, 4u, 4u, 4u,
};

constexpr std::uint16_t kIscii57003Len[131u] = {
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 1u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 1u, 2u, 1u, 1u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u,
   2u, 2u, 2u, 1u, 2u, 1u, 1u, 2u, 2u, 1u, 1u, 2u, 2u, 2u, 2u, 2u,
};

constexpr std::uint8_t kIscii57003Width[131u] = {
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
};

// cp 57004 ISCII (.NET byte-plane, 135 runs over 239 mapped bytes, 17 unmapped slots)
constexpr std::uint16_t kIscii57004Lead[135u] = {
   0u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 8u, 4u, 4u, 4u, 6u, 2u, 4u, 2u, 4u, 2u, 4u, 2u,
   2u, 2u, 4u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 4u, 2u, 2u, 2u, 2u, 4u, 4u, 4u, 4u,
   2u, 2u, 4u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 4u, 2u, 4u, 2u, 14u, 2u, 4u, 4u, 4u, 4u,
};

constexpr std::uint16_t kIscii57004Trail[135u] = {
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
};

constexpr std::uint32_t kIscii57004Cp[135u] = {
   0u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 5576u, 6u, 4u, 4u, 12u, 0u, 2u, 4u, 4u, 0u, 2u,
   0u, 0u, 8u, 2u, 4u, 0u, 4u, 2u, 0u, 0u, 8u, 2u, 0u, 0u, 8u, 4u, 0u, 0u, 0u, 8u, 2u, 4u, 4u,
   4u, 4u, 0u, 4u, 10u, 4u, 4u, 8u, 4u, 0u, 4u, 4u, 0u, 10370u, 16317u, 4u, 5998u, 4u, 4u, 4u,
   4u,
};

constexpr std::uint16_t kIscii57004Len[135u] = {
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 1u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 1u, 2u, 1u, 2u, 1u, 2u, 1u, 1u,
   1u, 2u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u,
   1u, 2u, 1u, 2u, 2u, 1u, 2u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 1u,
};

constexpr std::uint8_t kIscii57004Width[135u] = {
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
};

// cp 57005 ISCII (.NET byte-plane, 129 runs over 242 mapped bytes, 14 unmapped slots)
constexpr std::uint16_t kIscii57005Lead[129u] = {
   0u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 6u, 4u, 2u, 4u, 4u, 4u, 2u, 4u, 2u, 2u, 4u, 2u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 2u, 2u, 4u, 2u, 4u, 2u, 14u, 4u, 4u, 4u, 4u,
};

constexpr std::uint16_t kIscii57005Trail[129u] = {
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
};

constexpr std::uint32_t kIscii57005Cp[129u] = {
   0u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 5830u, 4u, 4u, 4u, 4u, 4u, 6u, 4u, 0u, 4u, 4u,
   0u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 0u, 4u, 4u, 4u, 2u, 4u, 4u, 0u, 4u, 4u, 4u, 10u,
   4u, 4u, 8u, 4u, 0u, 4u, 4u, 0u, 10114u, 16317u, 6256u, 4u, 4u, 4u, 4u,
};

constexpr std::uint16_t kIscii57005Len[129u] = {
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 1u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 2u, 1u, 1u, 2u, 1u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 2u, 2u, 1u, 2u, 2u,
   2u, 2u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 2u, 2u, 2u, 2u, 2u,
};

constexpr std::uint8_t kIscii57005Width[129u] = {
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
};

// cp 57006 ISCII (.NET byte-plane, 131 runs over 242 mapped bytes, 14 unmapped slots)
constexpr std::uint16_t kIscii57006Lead[131u] = {
   0u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 6u, 4u, 2u, 4u, 4u, 4u, 2u, 2u, 4u, 2u, 2u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 4u, 4u, 4u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 4u,
   6u, 4u, 4u, 4u, 2u, 4u, 2u, 2u, 4u, 4u, 2u, 14u, 4u, 4u, 4u, 4u,
};

constexpr std::uint16_t kIscii57006Trail[131u] = {
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
};

constexpr std::uint32_t kIscii57006Cp[131u] = {
   0u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4550u, 4u, 4u, 4u, 4u, 4u, 8u, 0u, 2u, 6u, 0u,
   2u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 0u, 4u, 4u, 4u, 98u, 93u, 0u, 4u, 0u, 0u, 11u,
   20u, 4u, 12u, 4u, 4u, 10u, 0u, 2u, 6u, 0u, 2u, 11394u, 16317u, 4976u, 4u, 4u, 4u, 4u,
};

constexpr std::uint16_t kIscii57006Len[131u] = {
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 1u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 1u, 2u, 1u, 1u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 2u, 2u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u,
   2u, 2u, 2u, 1u, 2u, 1u, 1u, 2u, 2u, 1u, 1u, 2u, 2u, 2u, 2u, 2u,
};

constexpr std::uint8_t kIscii57006Width[131u] = {
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
};

// cp 57007 ISCII (.NET byte-plane, 130 runs over 242 mapped bytes, 14 unmapped slots)
constexpr std::uint16_t kIscii57007Lead[130u] = {
   0u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 6u, 4u, 2u, 4u, 4u, 4u, 2u, 2u, 4u, 2u, 2u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 4u, 4u, 4u, 2u, 2u, 2u, 4u, 2u, 2u, 4u, 6u,
   4u, 4u, 4u, 2u, 4u, 2u, 2u, 4u, 4u, 2u, 14u, 4u, 4u, 4u, 4u,
};

constexpr std::uint16_t kIscii57007Trail[130u] = {
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
};

constexpr std::uint32_t kIscii57007Cp[130u] = {
   0u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 5318u, 4u, 4u, 4u, 4u, 4u, 8u, 0u, 2u, 0u, 6u,
   2u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 0u, 4u, 4u, 4u, 98u, 93u, 0u, 4u, 2u, 13u, 20u,
   4u, 12u, 4u, 4u, 10u, 0u, 2u, 6u, 0u, 2u, 10626u, 16317u, 5744u, 4u, 4u, 4u, 4u,
};

constexpr std::uint16_t kIscii57007Len[130u] = {
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 1u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 1u, 2u, 1u, 1u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 2u, 2u, 2u, 1u, 1u, 1u, 2u, 1u, 1u, 2u, 2u, 2u,
   2u, 2u, 1u, 2u, 1u, 1u, 2u, 2u, 1u, 1u, 2u, 2u, 2u, 2u, 2u,
};

constexpr std::uint8_t kIscii57007Width[130u] = {
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
};

// cp 57008 ISCII (.NET byte-plane, 128 runs over 241 mapped bytes, 15 unmapped slots)
constexpr std::uint16_t kIscii57008Lead[128u] = {
   0u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 8u, 4u, 4u, 4u, 4u, 2u, 4u, 2u, 2u, 4u, 2u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 2u, 2u, 4u, 2u, 4u, 2u, 14u, 4u, 4u, 4u, 4u,
};

constexpr std::uint16_t kIscii57008Trail[128u] = {
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
};

constexpr std::uint32_t kIscii57008Cp[128u] = {
   0u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 6088u, 6u, 4u, 4u, 4u, 6u, 4u, 0u, 4u, 4u, 0u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 0u, 4u, 4u, 4u, 2u, 4u, 4u, 0u, 4u, 4u, 4u, 10u, 4u,
   4u, 8u, 4u, 0u, 4u, 4u, 0u, 9858u, 16317u, 6512u, 4u, 4u, 4u, 4u,
};

constexpr std::uint16_t kIscii57008Len[128u] = {
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 1u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 1u, 2u, 1u, 1u, 2u, 1u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 2u, 2u, 1u, 2u, 2u, 2u,
   2u, 1u, 1u, 2u, 1u, 2u, 1u, 1u, 2u, 2u, 2u, 2u, 2u,
};

constexpr std::uint8_t kIscii57008Width[128u] = {
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
};

// cp 57009 ISCII (.NET byte-plane, 127 runs over 241 mapped bytes, 15 unmapped slots)
constexpr std::uint16_t kIscii57009Lead[127u] = {
   0u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 8u, 4u, 4u, 4u, 4u, 2u, 4u, 2u, 2u, 4u, 2u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 2u, 2u, 4u, 2u, 4u, 2u, 14u, 4u, 4u, 4u, 4u,
};

constexpr std::uint16_t kIscii57009Trail[127u] = {
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
};

constexpr std::uint32_t kIscii57009Cp[127u] = {
   0u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 6344u, 6u, 4u, 4u, 4u, 6u, 4u, 0u, 4u, 4u, 0u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 0u, 4u, 4u, 4u, 2u, 4u, 4u, 4u, 4u, 4u, 10u, 4u, 4u,
   8u, 4u, 0u, 4u, 4u, 0u, 9602u, 16317u, 6768u, 4u, 4u, 4u, 4u,
};

constexpr std::uint16_t kIscii57009Len[127u] = {
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 1u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 1u, 2u, 1u, 1u, 2u, 1u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 1u, 2u, 2u, 2u, 2u,
   1u, 1u, 2u, 1u, 2u, 1u, 1u, 2u, 2u, 2u, 2u, 2u,
};

constexpr std::uint8_t kIscii57009Width[127u] = {
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
};

// cp 57010 ISCII (.NET byte-plane, 130 runs over 242 mapped bytes, 14 unmapped slots)
constexpr std::uint16_t kIscii57010Lead[130u] = {
   0u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 6u, 4u, 2u, 4u, 4u, 4u, 2u, 2u, 4u, 2u, 2u, 4u,
   2u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 2u, 4u, 4u, 4u, 4u, 2u, 4u, 2u, 4u, 4u, 4u, 4u,
   4u, 4u, 2u, 4u, 2u, 2u, 4u, 2u, 2u, 2u, 14u, 4u, 4u, 4u, 4u,
};

constexpr std::uint16_t kIscii57010Trail[130u] = {
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
};

constexpr std::uint32_t kIscii57010Cp[130u] = {
   0u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 5062u, 4u, 4u, 4u, 4u, 4u, 8u, 0u, 3u, 0u, 12u,
   3u, 8u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 2u, 4u, 4u, 4u, 2u, 2u, 4u, 2u, 4u, 4u, 4u, 10u,
   4u, 4u, 10u, 0u, 3u, 12u, 0u, 3u, 8u, 10880u, 16317u, 5488u, 4u, 4u, 4u, 4u,
};

constexpr std::uint16_t kIscii57010Len[130u] = {
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 1u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 1u, 2u, 1u, 1u, 2u, 1u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 1u, 2u, 2u, 2u, 2u, 1u, 2u, 1u, 2u, 2u, 1u, 2u, 2u,
   2u, 1u, 2u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u,
};

constexpr std::uint8_t kIscii57010Width[130u] = {
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
};

// cp 57011 ISCII (.NET byte-plane, 127 runs over 238 mapped bytes, 18 unmapped slots)
constexpr std::uint16_t kIscii57011Lead[127u] = {
   0u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 8u, 4u, 4u, 4u, 6u, 2u, 4u, 2u, 2u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 2u, 2u, 4u, 4u, 4u, 4u, 2u, 4u, 2u, 4u, 2u, 6u, 4u, 4u, 4u,
   2u, 4u, 2u, 2u, 4u, 4u, 2u, 14u, 4u, 4u, 4u, 4u,
};

constexpr std::uint16_t kIscii57011Trail[127u] = {
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
};

constexpr std::uint32_t kIscii57011Cp[127u] = {
   0u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4808u, 6u, 4u, 4u, 12u, 0u, 2u, 0u, 6u, 2u, 4u,
   4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u, 0u, 4u, 4u, 4u, 2u, 2u, 4u, 2u, 4u, 2u, 4u, 12u, 4u, 4u,
   10u, 0u, 2u, 6u, 0u, 2u, 11138u, 16317u, 5232u, 4u, 4u, 4u, 4u,
};

constexpr std::uint16_t kIscii57011Len[127u] = {
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 1u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u, 1u, 2u, 2u, 2u, 1u, 2u, 1u, 1u, 2u, 2u, 2u, 2u,
   2u, 2u, 2u, 2u, 2u, 2u, 2u, 1u, 1u, 2u, 2u, 2u, 2u, 1u, 2u, 1u, 2u, 1u, 2u, 2u, 2u, 1u, 1u,
   2u, 1u, 1u, 2u, 2u, 1u, 1u, 2u, 2u, 2u, 2u, 2u,
};

constexpr std::uint8_t kIscii57011Width[127u] = {
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
   1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u,
};

