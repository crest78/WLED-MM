#pragma once
// =====================================================================
//  Claudy : double démarrage WLED <-> firmware maison Claudy
//
//  WLED garde ses deux emplacements d'appli (app0 / app1). Le firmware
//  Claudy est installé dans celui que WLED n'utilise pas (via la page
//  « Mise à jour » de WLED). Ce usermod permet de rebasculer dessus :
//    - bouton entre GPIO 9 et GND (dos du panneau), maintenu 5 s (appui court = marche/arrêt WLED, inchangé) ;
//    - ou par l'API JSON : {"claudy":{"bascule":true}}.
// =====================================================================
#include "wled.h"
#include <esp_ota_ops.h>

#ifndef CLAUDY_BASCULE_PIN
#define CLAUDY_BASCULE_PIN 9
#endif

class ClaudyBasculeUsermod : public Usermod {
  private:
    uint32_t debutAppui = 0;
    bool demande = false;
    bool arme = false;   // encore tenu depuis la bascule précédente : attendre le relâchement

    static const esp_partition_t* autreAppli() {
      const esp_partition_t* moi = esp_ota_get_running_partition();
      const esp_partition_t* autre = esp_ota_get_next_update_partition(moi);
      if (!autre || autre == moi) return nullptr;
      esp_app_desc_t d;
      if (esp_ota_get_partition_description(autre, &d) != ESP_OK) return nullptr;
      return autre;
    }

    void basculer() {
      const esp_partition_t* a = autreAppli();
      if (!a) { USER_PRINTLN(F("Claudy : pas d'autre appli a lancer")); return; }
      if (esp_ota_set_boot_partition(a) != ESP_OK) return;
      USER_PRINTF("Claudy : bascule vers %s, redemarrage\n", a->label);
      delay(100);
      ESP.restart();
    }

  public:
    ClaudyBasculeUsermod(const char *name, bool enabled) : Usermod(name, enabled) {}

    void setup() override { pinMode(CLAUDY_BASCULE_PIN, INPUT_PULLUP); }

    void loop() override {
      if (demande) { demande = false; basculer(); }
      // lecture directe de la broche (c'est aussi le bouton 0 de WLED)
      if (!arme) { arme = digitalRead(CLAUDY_BASCULE_PIN) == HIGH; return; }
      if (digitalRead(CLAUDY_BASCULE_PIN) == LOW) {
        uint32_t t = millis();
        if (!debutAppui) debutAppui = t ? t : 1;
        if (t - debutAppui >= 5000) { debutAppui = 0; basculer(); }
      } else debutAppui = 0;
    }

    void readFromJsonState(JsonObject& root) override {
      JsonObject c = root[F("claudy")];
      if (!c.isNull() && c[F("bascule")] == true) demande = true;
    }

    void addToJsonInfo(JsonObject& root) override {
      JsonObject user = root["u"];
      if (user.isNull()) user = root.createNestedObject("u");
      JsonArray a = user.createNestedArray(F("Claudy (autre appli)"));
      const esp_partition_t* p = autreAppli();
      if (p) { esp_app_desc_t d; esp_ota_get_partition_description(p, &d); a.add(d.project_name); }
      else a.add(F("aucune"));
    }

    uint16_t getId() override { return USERMOD_ID_CLAUDY_BASCULE; }
};
