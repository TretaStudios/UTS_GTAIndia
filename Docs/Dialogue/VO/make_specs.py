"""Writes the A/B generation specs for the remaining characters (words = the DataTable lines, unchanged; accent and
emotion only through the v3 tag). Run once; vo_batch.py then skips takes that already exist."""
import json, os

HERE = os.path.dirname(os.path.abspath(__file__))


def spec(name, title, voice, speed, out, prefix, lines):
    data = {"title": title, "voice_id": voice, "model": "eleven_v3", "stability": 0.5, "speed": speed,
            "out_dir": "Saved/VO_Review/" + out, "lines": []}
    for row, roman, dev, a, b in lines:
        data["lines"].append({"id": row, "roman": roman,
                              "takes": {"A": "[{}, {}] {}".format(prefix, a, dev), "B": "[{}, {}] {}".format(prefix, b, dev)}})
    json.dump(data, open(os.path.join(HERE, name), "w", encoding="utf-8"), ensure_ascii=False, indent=2)
    print(name, len(lines))


spec("Player_variations.json", "Player (Yadavji)", "IHl72D4EkKljDVAjDhsj", 1.0, "Player", "Bihari accent", [
    ("Shop_P1", "Gupta ji, Bhai ka hafta de do. Jhanjhat kyun karna?", "गुप्ता जी, भाई का हफ़्ता दे दो। झंझट क्यों करना?", "nervous but firm", "polite, calm"),
    ("Shop_T1", "Hafta nikaal, warna dukaan nahi bachegi!", "हफ़्ता निकाल, वरना दुकान नहीं बचेगी!", "aggressive, shouting", "threatening, low"),
    ("Cop_BribeOffer", "Saab, ye lo… ₹500. Chai-paani ke liye.", "साब, ये लो... पाँच सौ। चाय-पानी के लिए।", "nervous, sly", "whispering, sly"),
    ("Cop_DenyAnswer", "Kuch nahi kiya, saab. Bas ghoom raha tha.", "कुछ नहीं किया, साब। बस घूम रहा था।", "nervous, innocent", "casual, fake innocent"),
])

spec("Gupta_variations.json", "Gupta (Bhola)", "KJoVndFL5L6d6P19lOUk", 1.0, "Gupta", "Bihari accent, comic", [
    ("Shop_01", "Haan bhai, kya chahiye?", "हाँ भाई, क्या चाहिए?", "friendly but wary", "suspicious"),
    ("Shop_P2", "Kaunsa Bhai? Ek paisa nahi milega. Nikal!", "कौन सा भाई? एक पैसा नहीं मिलेगा। निकल!", "indignant", "nervous bravado"),
    ("Shop_T2", "Dhamki deta hai? Chhotu, Raju — maaro isko!", "धमकी देता है? छोटू, राजू... मारो इसको!", "angry, panicked", "shouting for help"),
    ("Shop_Surrender", "Bas, bas! Mat maar… le, ₹2000.", "बस, बस! मत मार... ले, दो हज़ार।", "pleading, breathless", "whimpering"),
    ("Shop_Idle", "Aur kya chahiye ab? Jaa yahan se…", "और क्या चाहिए अब? जा यहाँ से...", "resentful mutter", "grumpy"),
])

spec("Havaldar_variations.json", "Havaldar (Tukaram, 1.1x) - Cop_LeaveChowki already picked", "9K2UKMcmIbg94SvrWWlu", 1.1,
     "Havaldar", "thick Marathi accent, Mumbai police havaldar", [
    ("Cop_Suspicious", "Ae, idhar aa!", "ए, इधर आ!", "gruff, commanding", "suspicious, calling out"),
    ("Cop_SeenCrime", "Police! Ruk wahin!", "पुलिस! रुक वहीं!", "loud command", "alarmed, shouting"),
    ("Cop_Question", "Kahan se aa raha hai? Kirana wale ke yahan tha kya?", "कहाँ से आ रहा है? किराना वाले के यहाँ था क्या?", "suspicious, probing", "stern, slow"),
    ("Cop_Deny", "Kuch nahi kiya? Dekhte hain…", "कुछ नहीं किया? देखते हैं...", "doubtful", "sarcastic"),
    ("Cop_Bribed", "Hmm… theek hai. Aaj maine kuch nahi dekha. Nikal.", "हम्म... ठीक है। आज मैंने कुछ नहीं देखा। निकल।", "smug, low", "greedy, satisfied"),
    ("Cop_NoMoney", "Jeb khaali hai? Toh seedha khada reh!", "जेब ख़ाली है? तो सीधा खड़ा रह!", "mocking, harsh", "angry"),
    ("Cop_Warn1", "Chal, jaa. Dobara dikha toh andar.", "चल, जा। दोबारा दिखा तो अंदर।", "stern, tired", "warning, low"),
    ("Cop_Warn2", "Phir se tu? Aakhri baar bol raha hoon — nikal yahan se!", "फिर से तू? आख़िरी बार बोल रहा हूँ... निकल यहाँ से!", "angry", "fed up, shouting"),
    ("Cop_IgnoredCall", "Ae! Sunai nahi deta kya?", "ए! सुनाई नहीं देता क्या?", "angry shout", "irritated"),
    ("Cop_Takedown", "Bahut ho gaya. Ab toh tu gaya!", "बहुत हो गया। अब तो तू गया!", "threatening", "furious"),
    ("Cop_Chase", "Ruk! Ruk ja, saale!", "रुक! रुक जा, साले!", "shouting, running, out of breath", "angry, running"),
    ("Cop_Search", "Kahan gaya… yahin kahin hoga.", "कहाँ गया... यहीं कहीं होगा।", "muttering, searching", "suspicious, quiet"),
    ("Cop_GiveUp", "Bhaag gaya. Agli baar nahi bachega.", "भाग गया। अगली बार नहीं बचेगा।", "disgusted, winded", "annoyed, muttering"),
    ("Cop_Arrest", "Chal, thane chal!", "चल, थाने चल!", "triumphant, gruff", "stern"),
    ("Cop_Dispatch", "Phone aaya hai. Chalo, dekhta hoon kya hua.", "फ़ोन आया है। चलो, देखता हूँ क्या हुआ।", "hurried", "tired, hurried"),
])

spec("PoliceGuard_variations.json", "Police guards (Raunak M) - Cop_Shout already picked", "BkueYlteGtCqHILZlONN", 1.0,
     "PoliceGuard", "Bollywood comedian style, Mumbai Bambaiya accent, no laughing", [
    ("Cop_Combat", "Police pe haath uthata hai? Maaro isko!", "पुलिस पे हाथ उठाता है? मारो इसको!", "outraged, exaggerated", "mock-angry, rubbery pitch"),
    ("Cop_DrawGun", "Haath upar! Warna goli maar dunga!", "हाथ ऊपर! वरना गोली मार दूँगा!", "shouting, nervous bravado", "exaggerated, shaky"),
    ("Cop_OfficerHit", "Arre! Pakdo isko!", "अरे! पकड़ो इसको!", "alarmed shout", "panicked"),
])

spec("Witness_variations.json", "Witnesses: male Bunty (shaky); female line Wit_Cower is in WitnessF", "aJvi405YOjCcIpwXXQn8", 1.0,
     "Witness", "young man", [
    ("Wit_Saw", "Arre! Gupta ji ko maar raha hai!", "अरे! गुप्ता जी को मार रहा है!", "shocked, funny-scared", "trembling, loud"),
    ("Wit_Runner", "Main police ko phone karta hoon!", "मैं पुलिस को फ़ोन करता हूँ!", "panicky, running", "scared but brave, comic"),
    ("Wit_Calling", "Hello, chowki? Kirana dukaan pe maar-peet ho rahi hai!", "हेलो, चौकी? किराना दुकान पे मार-पीट हो रही है!", "hurried whisper-shout", "panicky, fast"),
    ("Wit_Reported", "Haan saab, maine dekha usko. Jaldi aao!", "हाँ साब, मैंने देखा उसको। जल्दी आओ!", "breathless", "nervous, relieved"),
    ("Wit_Caught", "Nahi bhai, maine kuch nahi dekha! Kasam se!", "नहीं भाई, मैंने कुछ नहीं देखा! क़सम से!", "terrified, funny", "trembling, fast"),
    ("Wit_Scared", "Maaf karo bhai, main chup rahunga!", "माफ़ करो भाई, मैं चुप रहूँगा!", "cowering", "whimpering, comic"),
    ("Wit_Gunshot", "Goli chali! Bhaago!", "गोली चली! भागो!", "panic, screaming", "shrill, comic panic"),
    ("Wit_Beg", "Maaf karo bhai, jaane do mujhe!", "माफ़ करो भाई, जाने दो मुझे!", "pleading", "shaky, comic"),
    ("Wit_RunAway", "Bachao! Bhaago yahan se!", "बचाओ! भागो यहाँ से!", "panic", "screaming, running"),
    ("Wit_Retry", "Maine bhi dekha! Main police ko bulata hoon!", "मैंने भी देखा! मैं पुलिस को बुलाता हूँ!", "defiant fear", "nervous, brave"),
])

spec("WitnessF_variations.json", "Witness female (Kriti, fearful)", "49QFhMCjH5UKXIZ8gs7u", 1.0, "WitnessF", "young woman", [
    ("Wit_Cower", "Bachao! Koi bachao!", "बचाओ! कोई बचाओ!", "screaming, afraid", "terrified, crying out"),
])
