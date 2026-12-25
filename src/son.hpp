// Sons du mod : fichiers .wav/.mp3 du dossier volumetriks_sounds, decodes par Media Foundation, joues par XAudio2.
// Toutes les fonctions publiques sont appelees depuis le fil du jeu ; seul le chargement a son propre fil.
#pragma once
#include <windows.h>
#include <objbase.h>
#include <xaudio2.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>
#include <algorithm>
namespace boom::audio {

// les fichiers utilises (sons des addons GMod HBombs / GBombs, fournis par l'utilisateur)
inline const char*const FICHIERS[]={
 "airraid_siren_2.wav","nuclear_siren.wav","moab.mp3",
 "ex1.mp3","ex2.mp3","explosion_big.mp3","explosion_big_2.mp3","explosion_big_3.mp3","explosion_big_4.mp3","explosion_big_5.mp3","explosion_big_6.mp3","explosion_big_7.mp3",
 "nuke_init.mp3","abomb.mp3","abomb_big.mp3","tsar.mp3","fusionbomb_hb.mp3","blast_wave.mp3","nukerumbling.mp3"};
inline constexpr int NB_FICHIERS=int(sizeof FICHIERS/sizeof *FICHIERS);

struct Clip{WAVEFORMATEX f{};std::vector<BYTE> pcm;};
struct Voix{IXAudio2SourceVoice*v=nullptr;int tag=0;};
enum Tag{EFFET=0,SIRENE=1,TOUT=-1};

struct Etat{
 IXAudio2*xa=nullptr;IXAudio2MasteringVoice*maitre=nullptr;
 std::unordered_map<std::string,Clip> clips;   // ecrit par le chargeur, lu seulement une fois "pret"
 std::vector<Voix> voix;std::thread chargeur;std::atomic<bool> pret{false},stop{false};};
inline Etat&etat(){static Etat e;return e;}

inline bool decoder(const std::filesystem::path&chemin,Clip&c){
 IMFSourceReader*r=nullptr;if(FAILED(MFCreateSourceReaderFromURL(chemin.c_str(),nullptr,&r)))return false;
 bool ok=false;IMFMediaType*voulu=nullptr,*obtenu=nullptr;const DWORD flux=(DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM;
 if(SUCCEEDED(MFCreateMediaType(&voulu))){voulu->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Audio);voulu->SetGUID(MF_MT_SUBTYPE,MFAudioFormat_PCM);voulu->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE,16);
  if(SUCCEEDED(r->SetCurrentMediaType(flux,nullptr,voulu))&&SUCCEEDED(r->GetCurrentMediaType(flux,&obtenu))){
   WAVEFORMATEX*f=nullptr;UINT32 n=0;if(SUCCEEDED(MFCreateWaveFormatExFromMFMediaType(obtenu,&f,&n))){c.f=*f;c.f.wFormatTag=WAVE_FORMAT_PCM;c.f.cbSize=0;CoTaskMemFree(f);
    while(!etat().stop){DWORD drapeaux=0;IMFSample*s=nullptr;if(FAILED(r->ReadSample(flux,0,nullptr,&drapeaux,nullptr,&s)))break;
     if(s){IMFMediaBuffer*b=nullptr;if(SUCCEEDED(s->ConvertToContiguousBuffer(&b))){BYTE*d=nullptr;DWORD l=0;if(SUCCEEDED(b->Lock(&d,nullptr,&l))){c.pcm.insert(c.pcm.end(),d,d+l);b->Unlock();}b->Release();}s->Release();}
     if(drapeaux&MF_SOURCE_READERF_ENDOFSTREAM){ok=!c.pcm.empty();break;}
     if(c.pcm.size()>40u<<20)break;}}}}
 if(obtenu)obtenu->Release();if(voulu)voulu->Release();r->Release();return ok;}

using Journal=void(*)(const char*,...);

inline void demarrer(std::filesystem::path dossier,Journal journal){
 Etat&e=etat();e.stop=false;e.pret=false;
 e.chargeur=std::thread([dossier,journal]{Etat&e=etat();
  HRESULT co=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
  if(SUCCEEDED(MFStartup(MF_VERSION,MFSTARTUP_LITE))){
   int n=0;for(const char*nom:FICHIERS){if(e.stop)break;Clip c;if(decoder(dossier/nom,c)){e.clips[nom]=std::move(c);n++;}}
   MFShutdown();
   if(n&&!e.stop&&SUCCEEDED(XAudio2Create(&e.xa,0,XAUDIO2_DEFAULT_PROCESSOR))&&SUCCEEDED(e.xa->CreateMasteringVoice(&e.maitre))){e.pret=true;journal("sons : %d fichiers charges sur %d",n,NB_FICHIERS);}
   else if(!e.stop)journal("sons indisponibles (%d fichiers lus dans volumetriks_sounds) : sons du jeu a la place",n);}
  if(SUCCEEDED(co))CoUninitialize();});}

inline bool pret(){return etat().pret;}

// libere les voix terminees
inline void entretien(){Etat&e=etat();std::erase_if(e.voix,[](const Voix&v){XAUDIO2_VOICE_STATE s;v.v->GetState(&s,XAUDIO2_VOICE_NOSAMPLESPLAYED);if(s.BuffersQueued)return false;v.v->DestroyVoice();return true;});}

inline void couper(int tag=TOUT){Etat&e=etat();std::erase_if(e.voix,[tag](const Voix&v){if(tag!=TOUT&&v.tag!=tag)return false;v.v->Stop();v.v->DestroyVoice();return true;});}

inline bool jouer(const char*nom,float volume,int tag=EFFET){
 Etat&e=etat();if(!e.pret)return false;auto it=e.clips.find(nom);if(it==e.clips.end())return false;
 entretien();if(e.voix.size()>=24){e.voix.front().v->Stop();e.voix.front().v->DestroyVoice();e.voix.erase(e.voix.begin());}
 IXAudio2SourceVoice*v=nullptr;if(FAILED(e.xa->CreateSourceVoice(&v,&it->second.f)))return false;
 XAUDIO2_BUFFER b{};b.AudioBytes=UINT32(it->second.pcm.size());b.pAudioData=it->second.pcm.data();b.Flags=XAUDIO2_END_OF_STREAM;
 v->SetVolume(std::clamp(volume,0.f,1.f));
 if(FAILED(v->SubmitSourceBuffer(&b))||FAILED(v->Start())){v->DestroyVoice();return false;}
 e.voix.push_back({v,tag});return true;}

inline void arreter(){Etat&e=etat();e.stop=true;if(e.chargeur.joinable())e.chargeur.join();e.pret=false;couper();
 if(e.maitre){e.maitre->DestroyVoice();e.maitre=nullptr;}if(e.xa){e.xa->Release();e.xa=nullptr;}e.clips.clear();}
}
