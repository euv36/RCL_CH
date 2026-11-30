#include "help_ru.hpp"

namespace camera_cpp::laptop {

// Help text is ASCII: OpenCV Hershey cannot render Cyrillic, so Russian is transliterated.
const std::vector<HelpSection>& HelpRu::sections() {
    static const std::vector<HelpSection> kSections{
        {"main", "Glavnoe", {
            "Ctrl+V - vstavit adres istochnika iz bufera obmena.",
            "CONNECT - podklyuchitsya k Pi po IP ili otkryt lokalnuyu kameru po indeksu.",
            "BITMAP/L/A/B - pereklyuchit vid osnovnogo kadra: RGB ili kanaly Lab.",
            "PAUSE - priostanovit obrabotku kadrov.",
            "TARGET G1..G3 - vybrat vorota dlya kalibrovki porogov LAB.",
            "SAVE G1..G3 - sohranit cvet i porogi vorot na PK i otpravit na Pi.",
            "INFO - pokazat/skryt etu spravku.",
        }},
        {"gates", "Vorota", {
            "GATES - panel porogov i cvetov vorot (slaydery L/A/B min/max).",
            "Slaydery L/A/B min/max - nastroyka diapazona cveta vybrannogo TARGET.",
            "Klik po slayderu - izmenit znachenie; sohranyaetsya v saved_gates.json.",
            "SAVE G1..G3 - otpravit obnovlennye cveta vorot na Pi (PUB 5557).",
            "R/+/- - pereschet/sdvig porogov LAB po vydeleniyu v kadre.",
            "RESET THR - sbros porogov vybrannogo TARGET k znacheniyam po umolchaniyu (dvoynoe podtverzhdenie).",
        }},
        {"radar", "Radar", {
            "RADAR - vklyuchit/vyklyuchit panel radara (okno RADAR).",
            "Radar pokazyvaet naydennye vorota: ugol, distanciyu, rol OURS/OPP.",
            "BIND FIELD - privyazat kameru k polyu (field_map.json).",
            "POS - preset pozicii kamery: CENTER / OWN GOAL / MANUAL.",
        }},
        {"camera", "Kamera", {
            "CAM SET - nastroyki kamery (okno CAM SET).",
            "Slaydery exposure/brightness/... - UVC-kontroli; diapazony kanonicheskie.",
            "SAFE DEFAULTS - sbrosit nastroyki k bezopasnym znacheniyam.",
            "SAVE NOW - sohranit nastroyki lokalno (camera_settings.json).",
            "SEND TO PI - otpravit nastroyki na Pi (PUB 5559).",
            "ROLE OURS/OPP - naznachit rol vybrannym vorotam.",
            "Masshtab okna CAM SET - peretashchite kray okna ili +/- .",
        }},
        {"hsv", "HSV maska", {
            "HSV MASK - pokazat HSV-predstavlenie s maskami vorot.",
            "Maski vorot okrasheny cvetami iz saved_gates.json.",
        }},
        {"field", "Pole", {
            "BIND FIELD - privyazat kameru k polyu po naydennym vorotam.",
            "POS - preset pozicii: CENTER / OWN GOAL / MANUAL.",
            "TARGET G1..G3 - vybrat vorota dlya privyazki/kalibrovki.",
        }},
        {"status", "Status", {
            "Status soedineniya s Pi i sostoyanie zahvata kadra.",
            "PC UI NOW - mgnovennaya chastota obrabotki kadrov na PK.",
            "PC UI AVG - srednyaya chastota za poslednie 0.5 s.",
            "PI - metrika ot Raspberry Pi; PC ne podmenyaet PI.",
            "STALE - status Pi ustarel (net kadrov > 2 s); metrika skryta.",
            "UNAVAILABLE - net statusa ili sekcii; znachenie ne podstavlyaetsya.",
            "Nizhnie slaydery LAB otobrazhayut porogi vybrannogo TARGET G1..G3.",
        }},
    };
    return kSections;
}

std::string HelpRu::combined_text() {
    std::string text;
    for (const HelpSection& section : sections()) {
        if (!text.empty()) {
            text += "\n";
        }
        text += section.title + "\n";
        for (const std::string& line : section.lines) {
            text += line + "\n";
        }
    }
    return text;
}

} // namespace camera_cpp::laptop
