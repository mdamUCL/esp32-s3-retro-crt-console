// ====================================================================
// Retro CRT-TV Enclosure for ESP32-S3 N16R8, 2.01" JD9853 (240x296) & Ø30mm Speaker
// Version 5.0 (Opdateret til 2,01" JD9853 240x296 TFT SPI skærmmodul):
// - Tilpasset 2,01" JD9853 8-pin SPI modul i bredformat (296x240 landscape, pins mod højre):
//   * PCB mål: 50,8 x 35,05 mm (51,4 x 35,7 mm lomme inkl. print-tolerance)
//   * Aktivt skærmfelt (AA): 39,52 x 32,04 mm (udskæring 39,8 x 32,4 mm med CRT-hjørner R=4,0 mm)
// - Udvendige mål (70,4 x 58,0 mm) og alle 4 skruepositioner er 100% BEVARET,
//   så den nye frontramme passer direkte på den eksisterende bagkasse (crt_back)!
// - Knap-panel og højttalergitter rykket til X = 58,5 mm, så der er 100% frigang til 50,8 mm PCB
// ====================================================================

// Hvilken del skal vises/eksporteres:
// "assembly"  : Samlet TV oprejst med knapper, skærm og PCB-referencer
// "front"     : Frontramme (forside nedad) + 2 separate knapper med dud klar til print
// "back"      : Bagkasse lagt fladt klar til print (inkl. Ø30 mm højttaler-holder & ny vugge)
// "knobs"     : Kun de 2 separate knapper med dud
// "legs"      : 4 retro-fødder
part = "assembly"; // [assembly, front, back, knobs, legs]

// --- KOMPONENTMÅL (MÅLT MED LINEAL PÅ BRUGERENS FYSISKE BOARD) ---
// ESP32-S3 N16R8 Dual USB-C Board
esp_l            = 48.0;   // Selve printpladens længde (mm) langs X-aksen (ekskl. 1,5 mm USB-C udhæng)
esp_w            = 28.0;   // Selve printpladens bredde (mm) langs Y-aksen
esp_tol_l        = 0.6;    // Længde-tolerance i vuggen (48,6 mm total længde)
esp_tol_w        = 0.8;    // Bredde-tolerance i vuggen (28,8 mm total bredde - nem drop-in uden klem!)
esp_pcb_z        = 5.5;    // Z-højde på bæreskinnernes top (løftet fri af bundens hjørnerundinger)
usbc_protrude    = 1.5;    // USB-C metalstikkenes udhæng ud over højre PCB-kant (mm)

// USB-C portenes præcise placering målt fra forreste PCB-kant (pin 18 kanten):
// 3,4 mm (kant ved pin 18) + 9,0 mm (Port 1) + 1,8 mm (mellemrum) + 9,0 mm (Port 2) + 4,8 mm (kant ved G/5V/3V3) = 28,0 mm
// Port 1 (forrest): 3,4..12,4 mm (center = 7,9 mm, mellemrum-center = 13,3 mm)
// Port 2 (bagerst): 14,2..23,2 mm (center = 18,7 mm -> 10,8 mm centerafstand!)
usbc_front_off   = 7.9;    // Center af forreste USB-C fra forreste PCB-kant (mm)
usbc_spacing     = 10.8;   // Præcis centerafstand mellem de to USB-C porte (mm)
usbc_hole_w      = 9.6;    // Gennemgående hul bredde pr. port (giver 1,2 mm midter-stolpe præcis i mellemrummet!)
usbc_hole_h      = 4.6;    // Gennemgående hul højde pr. port (3,2 mm stik + 1,4 mm frigang)

// 2,01" JD9853 Skærm (240x296 IPS SPI 8-pin modul, monteret vandret 296x240 med pins mod højre)
// Præcise fabriksmål fra JD9853 mekanisk CAD-tegning:
// - PCB = 50,80 x 35,05 x 3,56 mm (LCM = 43,32 x 34,04 x 1,93 mm)
// - Aktivt felt (LCD AA) = 39,52 x 32,04 mm med hjørneradius LCD AA R8.2 (8,2 mm)!
// - Afstand fra PCB-kant (ved 8-pin header) til LCD AA = 5,29 mm
// - Afstand fra modsatte PCB-kant (ved FPC-bånd) til LCD AA = 50,80 - 39,52 - 5,29 = 5,99 mm
// - Afstand fra top/bund PCB-kant til LCD AA = 1,52 mm (centreret på 35,05 mm højde)
screen_view_w    = 44.4;   // Skærmudskæring bredde (LCM glas er 43,32 mm + tolerance så glasset går helt igennem)
screen_view_h    = 34.6;   // Skærmudskæring højde (LCM glas er 34,04 mm + tolerance så glasset går helt igennem)
screen_corner_r  = 8.2;    // Præcis fabrikshjørneradius fra datasheet: LCD AA R8.2 (8,2 mm)
screen_pcb_w     = 51.6;   // 2,01" PCB længde inkl. 0,8 mm print-tolerance (fabriksmål: 50,80 mm)
screen_pcb_h     = 35.6;   // 2,01" PCB højde inkl. 0,55 mm print-tolerance (fabriksmål: 35,05 mm)
screen_pcb_x0    = 3.0;    // Venstre PCB-lomme start (X = 3,0 .. 54,6 mm -> nominel PCB ligger ved X = 3,40 .. 54,20 mm)

// Ø40 mm Højttaler (placeret indvendigt på bagvæggen i crt_back)
// På linealfotos flugter højttalerens bund med linealens plastikkant (~3,5 mm under 0-stregen) og toppen når ~36,5 mm -> reelt Ø40,0 mm!
speaker_d        = 40.0;   // Højttalerens faktiske ydre diameter (mm)
speaker_tol      = 0.6;    // Tolerance så højttaleren glider nemt ned i ringen (Ø40,6 mm indvendig diameter!)
speaker_rim_h    = 4.5;    // Højde på fastholdelses-ring indvendigt fra bagvæggen
speaker_x        = 35.2;   // Centreret vandret på bagvæggen (tv_width / 2)
speaker_z        = 32.8;   // Centreret lodret over ESP32-boardet (giver frihøjde til både bundskinner og top)

// --- KABINET DIMENSIONER ---
wall             = 2.2;    // Solid godstykkelse (mm)
corner_r         = 5.0;    // Hjørneradius

tv_width         = 70.4;   // Fast bredde (70,4 mm) så den allerede printede front passer 100%!
tv_height        = 58.0;   // Højde (giver dedikerede zoner til ESP32, skruer og 1,54" skærm)
tv_depth_front   = 10.0;   // Dybde på frontramme
tv_depth_back    = 35.0;   // Dybde på bagkasse (+6 mm dybere så 28,0 mm board har god plads)

// --- SKRUER (M2 / M2.5) OG PLACERING ---
screw_x_left     = 7.2;
screw_x_right    = tv_width - 7.2;
screw_z_bot      = 13.8;
screw_z_top      = 51.6;

// M2 / M2.5 dimensioner
front_post_r     = 2.4;    // Ø4.8 mm skruetårn i fronten
front_pilot_r    = 1.05;   // Ø2.1 mm pilothul (passer til M2 / M2.5 selvskærende el. gevind)
back_boss_r      = 3.1;    // Ø6.2 mm massiv skruebrønd indvendigt i bagkassen
back_through_r   = 1.35;   // Ø2.7 mm gennemgangshul til M2 / M2.5 skrue
back_head_r      = 2.25;   // Ø4.5 mm forsænkning til skruehoved & skruetrækker
back_shoulder_y  = 5.0;    // 5 mm skruegreb i bagkassen før stop-skulderen

// --- SEPARATE KNAPPER MED "DUD" (STYRETAP TIL LIMNING) ---
knob_r           = 5.0;    // Ø10 mm knap
knob_h           = 3.2;    // Knap højde over fronten
dud_hole_r       = 2.0;    // Ø4.0 mm hul i frontpladen
dud_pin_r        = 1.88;   // Ø3.76 mm dud på knappen (~0.24 mm tolerance til 3D-print + lim)
dud_depth        = 2.4;    // Dybde på hul i fronten
dud_len          = 2.1;    // Længde på dud (0.3 mm kortere end hullet, så knappen slutter helt tæt)

knob_x           = 58.5;   // Centreret i højre panel (X = 53.5..63.5 mm -> helt fri af 50,8 mm skærm-PCB og skruetårne!)
knob1_z          = 41.0;   // Øverste knap
knob2_z          = 28.0;   // Nederste knap

// Skærmens aktive center iht. CAD-tegning (med FPC-bånd mod venstre og 8-pin header mod højre):
// Nominel PCB venstre kant (3,30 mm) + 5,99 mm FPC-kant + halv AA (19,76 mm) = 29,05 mm
screen_center_x  = 29.05;  // Præcist LCD AA center (X = 9,29 .. 48,81 mm -> 5,99 mm fra venstre PCB-kant, 5,29 mm fra højre PCB-kant)
screen_center_z  = 32.7;   // Aktivt skærmvindue Z = 16,6 .. 48,8 mm (1,52 mm fra top/bund PCB-kant ved Z = 15,18 .. 50,23 mm)

// --- ESP32 VUGGE & BARRIERE KOORDINATER I BAGKASSEN ---
pcb_right_stop_x = tv_width - 1.2;                   // X = 69,2 mm (1,0 mm flad udfræsning i højre væg!)
pcb_left_stop_x  = pcb_right_stop_x - (esp_l + esp_tol_l); // X = 20,6 mm (præcis 48,6 mm fra højre anlæg)
cradle_y_front   = 3.2;                              // Forreste indvendige kant i vuggen (Y = 3,2 mm)
cradle_y_back    = cradle_y_front + esp_w + esp_tol_w; // Bagerste indvendige kant i vuggen (Y = 32,0 mm -> 28,8 mm bred!)
pcb_nominal_y0   = cradle_y_front + esp_tol_w/2;     // Nominel forreste PCB-kant (Y = 3,6 mm)

$fn = 48;

// Hjælpefunktion: 2D afrundet kasse i X-Z planet, ekstruderet langs Y
module rounded_box_xz(w, h, d, r) {
    translate([r, 0, r])
    hull() {
        rotate([-90, 0, 0]) cylinder(r=r, h=d);
        translate([w - 2*r, 0, 0]) rotate([-90, 0, 0]) cylinder(r=r, h=d);
        translate([0, 0, h - 2*r]) rotate([-90, 0, 0]) cylinder(r=r, h=d);
        translate([w - 2*r, 0, h - 2*r]) rotate([-90, 0, 0]) cylinder(r=r, h=d);
    }
}

// --------------------------------------------------------------------
// SEPARAT RETRO DREJEKNAP MED DUD
// Printes med forsiden nedad (Z = 0) og dudden pegende opad (0% support!)
// --------------------------------------------------------------------
module retro_knob_for_print() {
    union() {
        // Selve knappen (ligger på Z = 0..knob_h)
        difference() {
            cylinder(r=knob_r, h=knob_h, $fn=36);
            // Indikator-rille på forsiden (ved Z=0, kun 0.6 mm dyb så den nemt bridges)
            translate([0, 0, -0.1])
                cube([knob_r * 1.4, 1.2, 0.7], center=true);
        }
        // Dudden (styretappen) der stikker op fra bagsiden af knappen (Z = knob_h .. knob_h + dud_len)
        translate([0, 0, knob_h])
            cylinder(r1=dud_pin_r, r2=dud_pin_r - 0.08, h=dud_len, $fn=30);
    }
}

// Knap orienteret som den sidder monteret på TV-fronten (til assembly preview)
module retro_knob_mounted() {
    translate([0, -knob_h, 0])
        rotate([-90, 0, 0]) retro_knob_for_print();
}

// --------------------------------------------------------------------
// FRONT DEL (Y går fra -tv_depth_front til 0. Forsiden ved Y = -tv_depth_front er 100% FLAD)
// --------------------------------------------------------------------
module crt_front() {
    difference() {
        union() {
            // Hovedramme
            translate([0, -tv_depth_front, 0])
                rounded_box_xz(tv_width, tv_height, tv_depth_front, corner_r);
        }

        // Hule indre, men vi friholder 2 små indvendige puder bag knaphullerne,
        // så blindhullet på 2.4 mm har en lukket bund og ikke bryder helt igennem
        difference() {
            translate([wall, -tv_depth_front + wall, wall])
                rounded_box_xz(tv_width - 2*wall, tv_height - 2*wall, tv_depth_front + 0.1, corner_r - 1);
            
            // Bevar indvendige puder bag knaphullerne (2,4 mm høje så 45° keglespidsen er 100% omsluttet)
            translate([knob_x, -tv_depth_front + wall - 0.2, knob1_z])
                rotate([-90, 0, 0]) cylinder(r=dud_hole_r + 1.8, h=2.4);
            translate([knob_x, -tv_depth_front + wall - 0.2, knob2_z])
                rotate([-90, 0, 0]) cylinder(r=dud_hole_r + 1.8, h=2.4);
        }

        // --- 2x BLINDHULLER PÅ FORSIDEN TIL KNAPPERNES "DUD" ---
        // Med ægte 45° keglespids (via hull) i bunden af hullet, så det printes med forsiden nedad helt uden support/bridging!
        translate([knob_x, -tv_depth_front - 0.1, knob1_z])
            rotate([-90, 0, 0])
            hull() {
                cylinder(r=dud_hole_r, h=dud_depth + 0.1, $fn=30);
                translate([0, 0, dud_depth + 0.1 + dud_hole_r]) cylinder(r=0.01, h=0.01, $fn=30);
            }
        translate([knob_x, -tv_depth_front - 0.1, knob2_z])
            rotate([-90, 0, 0])
            hull() {
                cylinder(r=dud_hole_r, h=dud_depth + 0.1, $fn=30);
                translate([0, 0, dud_depth + 0.1 + dud_hole_r]) cylinder(r=0.01, h=0.01, $fn=30);
            }

        // --- BUET CRT SKÆRMUDSKÆRING (44,4 x 34,6 mm så 2,01" JD9853 skærmglasset går helt igennem + 45° indvendig affasning til FPC) ---
        translate([screen_center_x, -tv_depth_front - 1, screen_center_z]) {
            rotate([-90, 0, 0])
            hull() {
                translate([-(screen_view_w/2 - screen_corner_r), -(screen_view_h/2 - screen_corner_r), 0]) cylinder(r=screen_corner_r, h=wall + 1.2);
                translate([(screen_view_w/2 - screen_corner_r), -(screen_view_h/2 - screen_corner_r), 0])  cylinder(r=screen_corner_r, h=wall + 1.2);
                translate([-(screen_view_w/2 - screen_corner_r), (screen_view_h/2 - screen_corner_r), 0])  cylinder(r=screen_corner_r, h=wall + 1.2);
                translate([(screen_view_w/2 - screen_corner_r), (screen_view_h/2 - screen_corner_r), 0])   cylinder(r=screen_corner_r, h=wall + 1.2);
            }
            // 45° indvendig affasning på de bagerste 0,8 mm af frontvæggen (giver plads til FPC-bånd uden udhæng!)
            rotate([-90, 0, 0])
            hull() {
                translate([-(screen_view_w/2 - screen_corner_r), -(screen_view_h/2 - screen_corner_r), 1.0 + wall - 0.8]) cylinder(r=screen_corner_r, h=0.05);
                translate([(screen_view_w/2 - screen_corner_r), -(screen_view_h/2 - screen_corner_r), 1.0 + wall - 0.8])  cylinder(r=screen_corner_r, h=0.05);
                translate([-(screen_view_w/2 - screen_corner_r), (screen_view_h/2 - screen_corner_r), 1.0 + wall - 0.8])  cylinder(r=screen_corner_r, h=0.05);
                translate([(screen_view_w/2 - screen_corner_r), (screen_view_h/2 - screen_corner_r), 1.0 + wall - 0.8])   cylinder(r=screen_corner_r, h=0.05);

                translate([-(screen_view_w/2 - screen_corner_r + 1.2), -(screen_view_h/2 - screen_corner_r + 0.4), 1.0 + wall + 0.2]) cylinder(r=screen_corner_r, h=0.1);
                translate([(screen_view_w/2 - screen_corner_r + 1.2), -(screen_view_h/2 - screen_corner_r + 0.4), 1.0 + wall + 0.2])  cylinder(r=screen_corner_r, h=0.1);
                translate([-(screen_view_w/2 - screen_corner_r + 1.2), (screen_view_h/2 - screen_corner_r + 0.4), 1.0 + wall + 0.2])  cylinder(r=screen_corner_r, h=0.1);
                translate([(screen_view_w/2 - screen_corner_r + 1.2), (screen_view_h/2 - screen_corner_r + 0.4), 1.0 + wall + 0.2])   cylinder(r=screen_corner_r, h=0.1);
            }
        }

        // --- HØJTTALERGITTER (Retro riller foran, centreret under knapperne og helt fri af skruetårn!) ---
        for (i = [0:3]) {
            translate([knob_x - 3.25, -tv_depth_front - 1, 6.2 + i*2.6])
                rotate([-90, 0, 0])
                hull() {
                    cylinder(r=0.75, h=wall + 1.2);
                    translate([6.5, 0, 0]) cylinder(r=0.75, h=wall + 1.2);
                }
        }
    }

    // --- MONTERINGSRAMME TIL 2,01" JD9853 DISPLAY (50,8 x 35,05 mm PCB med pins mod højre) ---
    pcb_left_x  = screen_pcb_x0;                 // X = 3.0 mm
    pcb_right_x = screen_pcb_x0 + screen_pcb_w;  // X = 54.4 mm (51,4 mm bred lomme)
    rail_thick  = 1.5;
    rail_depth  = 4.0;
    
    difference() {
        translate([0, -tv_depth_front + wall - 0.2, 0]) {
            union() {
                // Bund-skinne under 2,01" PCB (Z = 13.35 .. 14.85 mm, slutter ved X = 53.0 mm så den er helt fri af højttalergitteret!)
                translate([pcb_left_x, 0, screen_center_z - screen_pcb_h/2 - rail_thick])
                    cube([50.0, rail_depth + 0.2, rail_thick]);
                // Top-skinne over 2,01" PCB (Z = 50.55 .. 52.05 mm)
                translate([pcb_left_x, 0, screen_center_z + screen_pcb_h/2])
                    cube([pcb_right_x - pcb_left_x, rail_depth + 0.2, rail_thick]);
                // Venstre styrekant (centrerer skærmglasset/PCB mod venstre)
                translate([pcb_left_x - 0.8, 0, screen_center_z - screen_pcb_h/2 - rail_thick])
                    cube([0.8, rail_depth + 0.2, screen_pcb_h + 2*rail_thick]);
                // Højre stop-klodser ved X = 54.4 .. 55.6 mm (trukket fri af bund-gitteret så de kun sidder ved Z = 16.5..21.0 mm og Z = 44.5..52.05 mm)
                translate([pcb_right_x, 0, screen_center_z - screen_pcb_h/2 + 1.6])
                    cube([1.2, 2.4, 4.5]);
                translate([pcb_right_x, 0, screen_center_z + screen_pcb_h/2 + rail_thick - 5.5])
                    cube([1.2, 2.4, 5.5]);
            }
        }
        // Sikr frihøjde omkring de 3 skruetårne (nederste højre bruges ikke pga. USB-C og højttalergitter)
        for (xz = [[screw_x_left, screw_z_bot], [screw_x_left, screw_z_top], [screw_x_right, screw_z_top]]) {
            translate([xz[0], -tv_depth_front, xz[1]])
                rotate([-90, 0, 0]) cylinder(r=front_post_r + 0.6, h=tv_depth_front + 1);
        }
    }

    // 3 Skruetårne matchende de 3 skruebrønde i bagkassen (nederste højre er fjernet, så den ikke dækker højttalergitteret!)
    // De 2 venstre skruetårne er trukket 0,45 mm længere mod top/bund (inden for Ø2,7 mm frigangen i bagkassens gennemgangshul)
    // OG udvidet med en 45° support-fri skråkant over skærm-PCB'et (ved Z_print = 5,8 .. 6,8 mm),
    // så skruetårnene har fuld godstykkelse (1,4 mm væg) hele vejen rundt om skruehullet i toppen!
    difference() {
        union() {
            front_screw_post([screw_x_left,  screw_z_bot - 0.45]);
            front_screw_post([screw_x_left,  screw_z_top + 0.45]);
            front_screw_post([screw_x_right, screw_z_top]);
        }
        // Udfræsning til 2,01" PCB-hjørnerne i de nederste 3,6 mm (Y = -7,8 .. -4,2 mm) med 45° skrå overgang opad (Y = -4,2 .. -3,0 mm -> 0% support!)
        hull() {
            translate([pcb_left_x, -tv_depth_front + wall - 0.1, screen_center_z - screen_pcb_h/2])
                cube([screen_pcb_w, 3.7, screen_pcb_h]);
            translate([pcb_left_x, -tv_depth_front + wall + 3.6, screen_center_z - (screen_pcb_h - 2.4)/2])
                cube([screen_pcb_w, 1.2, screen_pcb_h - 2.4]);
        }
    }
}

// Skruetårn på fronten med støtte-vinge mod sidevæggen og mod top/bund-væggen
module front_screw_post(xz) {
    post_len   = tv_depth_front - wall + 0.2; // 8,0 mm total højde
    hole_depth = 5.2;                         // 5,2 mm dybt skruehul fra toppen (med 45° bund -> massiv bund i de nederste 2,8 mm!)
    translate([xz[0], -tv_depth_front + wall - 0.2, xz[1]])
        rotate([-90, 0, 0])
        difference() {
            union() {
                cylinder(r=front_post_r, h=post_len);
                // Ekstra gods på den side af skruetårnet der vender væk fra skærmen (mod top eller bund)
                if (xz[1] < tv_height/2) {
                    translate([-front_post_r, -1.2, 0]) cube([2*front_post_r, 1.2, post_len]);
                } else {
                    translate([-front_post_r, 0, 0]) cube([2*front_post_r, 1.2, post_len]);
                }
                // Lille støtte-ribbe ud mod nærmeste X-sidevæg for ekstra styrke
                if (xz[0] < tv_width/2) {
                    translate([-(xz[0] - wall), -1.0, 0]) cube([xz[0] - wall, 2.0, post_len]);
                } else {
                    translate([0, -1.0, 0]) cube([tv_width - wall - xz[0], 2.0, post_len]);
                }
            }
            // Pilothul til M2 / M2.5 skrue i de øverste 5,2 mm med 45° keglespids i bunden (0% support!)
            hull() {
                translate([0, 0, post_len - hole_depth])
                    cylinder(r=front_pilot_r, h=hole_depth + 0.5, $fn=30);
                translate([0, 0, post_len - hole_depth - front_pilot_r])
                    cylinder(r=0.01, h=0.01, $fn=30);
            }
        }
}

// --------------------------------------------------------------------
// BAGKASSE (Y går fra 0 til +tv_depth_back = 35,0 mm)
// Lige 90° sidevægge så både forreste og bagerste USB-C flugter 100% med højre væg!
// --------------------------------------------------------------------
module crt_back_outer_hull() {
    hull() {
        // Lige sidevægge hele vejen fra Y=0 til Y=tv_depth_back - 1.2 mm
        rounded_box_xz(tv_width, tv_height, tv_depth_back - 1.2, corner_r);
        // Lille pæn 1,2 mm afrunding kun allerbagerst ved bagvæggen
        translate([1.0, tv_depth_back - 1.2, 1.0])
            rounded_box_xz(tv_width - 2.0, tv_height - 2.0, 1.2, corner_r - 0.5);
    }
}

module crt_back() {
    // Præcise Y-positioner for de to USB-C porte (10,8 mm centerafstand)
    usb_y1 = pcb_nominal_y0 + usbc_front_off;                // Y = 9,7 mm (Forreste USB-C)
    usb_y2 = pcb_nominal_y0 + usbc_front_off + usbc_spacing; // Y = 20,5 mm (Bagerste USB-C)
    // Z-center for USB-C portene: PCB bund (5,5 mm) + PCB (1,6 mm) + halv USB-C højde (1,6 mm) = 8,7 mm
    usb_z  = esp_pcb_z + 1.6 + 1.6;                          // Z = 8,7 mm

    intersection() {
        crt_back_outer_hull();

        union() {
            difference() {
                // Ydre form
                crt_back_outer_hull();

                // Hule indre (med lige indervægge!), MEN vi bevarer de 4 massive skruebrønde
                difference() {
                    translate([wall, -0.1, wall])
                        rounded_box_xz(tv_width - 2*wall, tv_height - 2*wall, tv_depth_back - wall + 0.1, corner_r - 1);

                    // Bevar massivt materiale til de 3 skruebrønde (nederste højre er fjernet for 100% fri adgang til USB-C / board-montering!)
                    back_screw_boss_solid([screw_x_left,  screw_z_bot]);
                    back_screw_boss_solid([screw_x_left,  screw_z_top]);
                    back_screw_boss_solid([screw_x_right, screw_z_top]);
                }

                // --- FLAD 1,0 MM UDFRÆSNING PÅ INDERSIDEN AF HØJRE VÆG (med 45° skråkant øverst under print -> 0% udhæng!) ---
                // Fjerner 100% af de runde hjørner (både i Z og Y) der hvor printpladen møder højre væg,
                // så printets flade højre kant hviler mod en 100% plan væg ved X = 69,2 mm,
                // og de 1,5 mm udhængende USB-C stik når helt ud til X = 70,7 mm!
                hull() {
                    translate([tv_width - wall - 2.0, cradle_y_front - 0.3, esp_pcb_z - 0.5])
                        cube([2.0 + 1.0, (cradle_y_back - cradle_y_front) + 0.6, 5.8]);
                    translate([tv_width - wall - 2.0, -0.2, esp_pcb_z - 0.5])
                        cube([0.05, (cradle_y_back - cradle_y_front) + 3.6, 5.8]);
                }

                // --- 3x SKRUEHULLER MED FAST STOP-SKULDER OG 45° OVERGANG ---
                back_screw_cut([screw_x_left,  screw_z_bot]);
                back_screw_cut([screw_x_left,  screw_z_top]);
                back_screw_cut([screw_x_right, screw_z_top]);

                // --- 2x USB-C UDSKÆRINGER I HØJRE SIDE (10,8 mm centerafstand) ---
                // Port 1 (Forreste USB-C ved Y = 9,7 mm)
                translate([tv_width - 6, usb_y1, usb_z])
                    rotate([0, 90, 0])
                    hull() {
                        translate([0, -(usbc_hole_w - usbc_hole_h)/2, 0]) cylinder(r=usbc_hole_h/2, h=12, $fn=32);
                        translate([0,  (usbc_hole_w - usbc_hole_h)/2, 0]) cylinder(r=usbc_hole_h/2, h=12, $fn=32);
                    }

                // Port 2 (Bagerste USB-C ved Y = 20,5 mm)
                translate([tv_width - 6, usb_y2, usb_z])
                    rotate([0, 90, 0])
                    hull() {
                        translate([0, -(usbc_hole_w - usbc_hole_h)/2, 0]) cylinder(r=usbc_hole_h/2, h=12, $fn=32);
                        translate([0,  (usbc_hole_w - usbc_hole_h)/2, 0]) cylinder(r=usbc_hole_h/2, h=12, $fn=32);
                    }

                // --- UDVENDIG STIK-FORSÆNKNING PÅ HØJRE YDERVÆG (0,7 mm dyb, med 45° skråkant så 0% udhæng!) ---
                // Giver plads til gummikraven på tykke USB-C kabler og USB-sticks så de klikker 100% i bund
                hull() {
                    translate([tv_width - 0.7, usb_y1 - 6.2, usb_z - 3.6])
                        cube([2.0, usbc_spacing + 12.4, 7.2]);
                    translate([tv_width + 0.01, usb_y1 - 6.95, usb_z - 3.6])
                        cube([1.3, usbc_spacing + 13.9, 7.2]);
                }

                // --- KØLERIBBER PÅ TOPPEN (Mellem de øverste skruebrønde) ---
                for (k = [0:5]) {
                    translate([tv_width/2 - 15 + k*6, 6, tv_height - 5])
                        cube([2.0, tv_depth_back - 12, 8]);
                }

                // --- LYDRILLER I BAGVÆGGEN TIL Ø30 MM HØJTTALER ---
                speaker_back_grille();
            }

            // Rummelig drop-in vugge (28,8 x 48,6 mm) + massiv stop-barriere til ESP32-S3 boardet
            esp_cradle_and_barrier();

            // Indvendig Ø30 mm højttaler-holder på bagvæggen
            speaker_mount_ring();
        }
    }
}

// Lydudskæringer i bagvæggen bag Ø40 mm højttaleren
module speaker_back_grille() {
    slot_lens = [16, 25, 30, 25, 16];
    for (idx = [0:4]) {
        z_off = (idx - 2) * 5.4;
        s_len = slot_lens[idx];
        translate([speaker_x, tv_depth_back - wall - 1.0, speaker_z + z_off])
            rotate([-90, 0, 0])
            hull() {
                translate([-s_len/2, 0, 0]) cylinder(r=0.9, h=wall + 2.5, $fn=24);
                translate([ s_len/2, 0, 0]) cylinder(r=0.9, h=wall + 2.5, $fn=24);
            }
    }
}

// Indvendig fastholdelsesring til Ø40 mm højttaler på bagvæggen (vokser lodret op fra printpladen -> 0% support!)
module speaker_mount_ring() {
    r_inner = (speaker_d + speaker_tol) / 2; // 20.3 mm (Ø40.6 mm indvendigt!)
    r_outer = r_inner + 1.6;                 // 21.9 mm (Ø43.8 mm udvendigt)
    r_lip   = r_inner - 1.6;                 // 18.7 mm (1,6 mm bred anlægskant til højttalerens yderkant)
    back_inner_y = tv_depth_back - wall;

    translate([speaker_x, back_inner_y + 0.2, speaker_z])
        rotate([90, 0, 0]) {
            difference() {
                union() {
                    cylinder(r=r_outer, h=speaker_rim_h + 0.2, $fn=72);
                }
                translate([0, 0, 1.0])
                    cylinder(r=r_inner, h=speaker_rim_h + 1.0, $fn=72);
                translate([0, 0, -0.1])
                    cylinder(r=r_lip, h=speaker_rim_h + 1.0, $fn=72);

                // 3 brede åbne udskæringer (top, bund OG højre side) helt ned til z=0.2 mm til højttalerens sorte lodde-klump og ledninger
                translate([0, -r_outer + 2, speaker_rim_h/2 + 0.6])
                    cube([16.0, 8.0, speaker_rim_h + 0.8], center=true);
                translate([0, r_outer - 2, speaker_rim_h/2 + 0.6])
                    cube([16.0, 8.0, speaker_rim_h + 0.8], center=true);
                translate([r_outer - 2, 0, speaker_rim_h/2 + 0.6])
                    cube([8.0, 16.0, speaker_rim_h + 0.8], center=true);
            }
        }
}

// Massiv ydre form til skruebrønd i bagkassen
// Nederste skruebrønde er fladet en anelse på undersiden (Z >= 11,0 mm), så der er ekstra frihøjde over USB-C!
module back_screw_boss_solid(xz) {
    difference() {
        translate([xz[0], 0, xz[1]])
            rotate([-90, 0, 0]) {
                cylinder(r=back_boss_r, h=tv_depth_back);
                // Forbind skruebrønden til nærmeste X-ydervæg
                if (xz[0] < tv_width/2) {
                    rib_w = xz[0] - 2.0;
                    translate([-rib_w, -1.5, 0]) cube([rib_w, 3.0, tv_depth_back]);
                } else {
                    rib_w = (tv_width - 2.0) - xz[0];
                    translate([0, -1.5, 0]) cube([rib_w, 3.0, tv_depth_back]);
                }
            }
        // Sikr at undersiden af nederste højre skruebrønd aldrig går længere ned end Z = 11.0 mm over USB-C portene
        if (xz[1] < 20) {
            translate([0, -1, 0])
                cube([tv_width, tv_depth_back + 2, 11.0]);
        }
    }
}

// Udskæring indeni skruebrønden (gennemgangshul + ægte 45° skulder + forsænkningskanal til skruehoved)
module back_screw_cut(xz) {
    cone_h = back_head_r - back_through_r; // Præcis 45 graders overgang (0.90 mm)
    translate([xz[0], 0, xz[1]])
        rotate([-90, 0, 0]) {
            // 1. Gennemgangshul til M2 / M2.5 skruegevind ved samlingen (Y = 0 .. back_shoulder_y)
            translate([0, 0, -0.5])
                cylinder(r=back_through_r, h=back_shoulder_y + cone_h, $fn=36);
            // 2. Ægte 45° kegle-skulder + forsænkningskanal i ét samlet hull() helt uden trin!
            hull() {
                translate([0, 0, back_shoulder_y])
                    cylinder(r=back_through_r, h=0.1, $fn=36);
                translate([0, 0, back_shoulder_y + cone_h])
                    cylinder(r=back_head_r, h=tv_depth_back, $fn=36);
            }
        }
}

// --------------------------------------------------------------------
// ESP32-S3 DROP-IN VUGGE (28,8 x 48,6 mm) & MASSIV STOP-BARRIERE (100% SUPPORT-FRI)
// Stik USB-C portene skråt ind i hullerne i højre side først, og læg venstre ende
// ned på bæreskinnerne lige foran den 6 mm høje stop-barriere!
// --------------------------------------------------------------------
module esp_cradle_and_barrier() {
    base_z      = wall - 0.2;                // Z = 2,0 mm (forankret i bundvæggen)
    rail_h      = esp_pcb_z - base_z;        // 3,5 mm høje sveller -> top ved Z = 5,5 mm
    guide_top_z = esp_pcb_z + 2.2;           // Z = 7,7 mm (2,2 mm høje side-styr i Y, helt uden klik-kløer!)
    barrier_z   = esp_pcb_z + 2.8;           // Z = 8,3 mm (2,8 mm over bæreskinnerne -> dækker hele 1,6 mm PCB + 1,2 mm ekstra, men nem at vippe over!)
    back_wall_y = tv_depth_back - wall + 0.2;// Y = 33,0 mm (forankret i bagvæggen -> Z_print = 0 på printpladen!)

    // 1. MASSIV VENSTRE STOP-BARRIERE VED X = 20,6 mm (48,6 mm fra højre væg-udfræsning)
    // 4,5 mm tyk massiv blok forankret i både bundvæg og bagvæg (vokser 100% lodret op fra printpladen -> 0% support!)
    translate([pcb_left_stop_x - 4.5, cradle_y_front, base_z])
        cube([4.5, back_wall_y - cradle_y_front, barrier_z - base_z]);

    // 2. TRE TVÆRGÅENDE BÆRESKINNER UNDER BOARDET (Top ved Z = 5,5 mm)
    // Med glatte, åbne side-styr ved Y = 3,2 mm og Y = 32,0 mm (28,8 mm bred vugge til 28,0 mm board!)
    for (rail_x = [pcb_left_stop_x + 2.5, pcb_left_stop_x + 19.5, pcb_right_stop_x - 12.0]) {
        // Bæreskinne under printet (fra Y = 0,4 mm helt ind i bagvæggen ved Y = 33,0 mm)
        translate([rail_x, 0.4, base_z])
            cube([4.2, back_wall_y - 0.4, rail_h]);

        // Bagerste Y-styr ved Y = 32,0 mm (ligger direkte på bagvæggen/printpladen -> 0% udhæng!)
        translate([rail_x, cradle_y_back, base_z])
            cube([4.2, back_wall_y - cradle_y_back, guide_top_z - base_z]);

        // Forreste Y-styr ved Y = 0,4 .. 3,2 mm med 45° skråkant (fra Y=3,2 ved Z=5,5 til Y=1,0 ved Z=7,7)
        // Giver både 100% support-frit 3D-print (45° vinkel) OG en tragt der styrer boardet lige ned i vuggen!
        hull() {
            translate([rail_x, 0.4, base_z])
                cube([4.2, cradle_y_front - 0.4, rail_h]);
            translate([rail_x, 0.4, base_z])
                cube([4.2, 0.6, guide_top_z - base_z]);
        }
    }
}

// --------------------------------------------------------------------
// RETRO VINKLEDE FØDDER
// --------------------------------------------------------------------
module retro_leg() {
    cylinder(r1=2.2, r2=3.6, h=8);
}

// --------------------------------------------------------------------
// RENDER KONTROL
// --------------------------------------------------------------------
if (part == "assembly") {
    // 1. Vintage frontramme
    color([0.88, 0.85, 0.78]) crt_front();

    // 2. De 2 separate knapper vist monteret i deres huller
    color([0.35, 0.32, 0.30]) {
        translate([knob_x, -tv_depth_front, knob1_z]) retro_knob_mounted();
        translate([knob_x, -tv_depth_front, knob2_z]) retro_knob_mounted();
    }

    // 3. Bagkasse med ny 28,8 x 48,6 mm vugge, stop-barriere, Ø30mm højttaler-holder og 2x USB-C
    color([0.22, 0.22, 0.24, 0.90]) crt_back();

    // 4. 4 Fødder
    color([0.55, 0.38, 0.22]) {
        translate([11, -tv_depth_front + 5, 0]) rotate([15, -15, 0]) translate([0,0,-7]) retro_leg();
        translate([tv_width - 11, -tv_depth_front + 5, 0]) rotate([15, 15, 0]) translate([0,0,-7]) retro_leg();
        translate([13, tv_depth_back - 6, 0]) rotate([-15, -15, 0]) translate([0,0,-7]) retro_leg();
        translate([tv_width - 13, tv_depth_back - 6, 0]) rotate([-15, 15, 0]) translate([0,0,-7]) retro_leg();
    }
    
    // 5. Skærmglas (39,52 x 32,04 mm aktivt felt til 2,01" JD9853)
    color([0.15, 0.55, 0.75, 0.75])
        translate([screen_center_x, -tv_depth_front + 0.4, screen_center_z])
        cube([screen_view_w, 0.4, screen_view_h], center=true);

    // 6. 2,01" JD9853 PCB reference (50,8 x 35,05 mm med pins til højre, vist i blå)
    %color([0.2, 0.4, 0.85, 0.45])
        translate([screen_pcb_x0 + 0.3, -tv_depth_front + wall + 1.8, screen_center_z - 35.05/2])
        cube([50.8, 1.6, 35.05]);

    // 7. ESP32-S3 board reference (48,0 x 28,0 mm PCB + 2x USB-C med 1,5 mm udhæng og 10,8 mm afstand)
    %color([0.1, 0.7, 0.2, 0.6]) {
        translate([pcb_right_stop_x - esp_l, pcb_nominal_y0, esp_pcb_z])
            cube([esp_l, esp_w, 1.6]);
        // De 2 USB-C stik på højre kant
        translate([pcb_right_stop_x - 7.5, pcb_nominal_y0 + usbc_front_off - 4.5, esp_pcb_z + 1.6])
            cube([7.5 + usbc_protrude, 9.0, 3.2]);
        translate([pcb_right_stop_x - 7.5, pcb_nominal_y0 + usbc_front_off + usbc_spacing - 4.5, esp_pcb_z + 1.6])
            cube([7.5 + usbc_protrude, 9.0, 3.2]);
    }

    // 8. Ø36 mm Højttaler reference på bagvæggen (vist i kobber/guld)
    %color([0.85, 0.65, 0.2, 0.55])
        translate([speaker_x, tv_depth_back - wall - 0.8, speaker_z])
        rotate([90, 0, 0]) cylinder(r=speaker_d/2, h=4.5);

} else if (part == "front") {
    // Fronten lagt med den helt flade FORSIDE NEDAD på printpladen (Z = 0) -> 0% support!
    translate([0, tv_height, tv_depth_front]) rotate([90, 0, 0]) crt_front();

    // De 2 separate knapper lagt lige ved siden af fronten med dudden pegende opad -> 0% support!
    translate([tv_width + 10, 15, 0]) retro_knob_for_print();
    translate([tv_width + 10, 32, 0]) retro_knob_for_print();

} else if (part == "back") {
    // Bagkassen lagt med bagvæggen fladt på printpladen (Z = 0) og åbningen opad som en skål (0% support!)
    translate([0, 0, tv_depth_back]) rotate([-90, 0, 0]) crt_back();

} else if (part == "plate") {
    // Samlet byggeplade: Front + 2 knapper til venstre, bagkasse til højre (10 mm mellemrum, 0% support!)
    translate([0, tv_height, tv_depth_front]) rotate([90, 0, 0]) crt_front();
    translate([tv_width + 10, 15, 0]) retro_knob_for_print();
    translate([tv_width + 10, 32, 0]) retro_knob_for_print();
    translate([tv_width + 25, 0, tv_depth_back]) rotate([-90, 0, 0]) crt_back();

} else if (part == "knobs") {
    translate([0, 0, 0])  retro_knob_for_print();
    translate([15, 0, 0]) retro_knob_for_print();

} else if (part == "legs") {
    for (x=[0:1], y=[0:1]) {
        translate([x*12, y*12, 0]) retro_leg();
    }
}
