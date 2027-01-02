#pragma once

namespace daw {
class CommandRegistry;
class IClips;
class IClipboard;
class IEffects;
class IDevices;
class IGroups;
class IExporter;
class IHistory;
class IInstruments;
class IAudioSetup;
class IAutomation;
class IMixer;
class INotes;
class ILevels;
class IPlugins;
class IProject;
class ISession;
class IStepClips;
class ISampler;
class IStems;
class ITakes;
class ITimbres;
class ITracks;
class ITransport;
class MapRouter;

void registerProjectCommands(CommandRegistry& registry, IProject& project);
void registerTransportCommands(CommandRegistry& registry, ITransport& transport);
void registerHistoryCommands(CommandRegistry& registry, IHistory& history);
void registerDeviceCommands(CommandRegistry& registry, IDevices& devices);
void registerAudioCommands(CommandRegistry& registry, IAudioSetup& audio);  // drivers, driver, buffer, rate, latency
void registerTrackCommands(CommandRegistry& registry, ITracks& tracks, const IDevices& devices);
void registerMixerCommands(CommandRegistry& registry, IMixer& mixer);
void registerAutomationCommands(CommandRegistry& registry, IAutomation& automation);  // "auto ls|sel|pts|add|mv|rm"
void registerLevelCommands(CommandRegistry& registry, ILevels& levels, ITracks& tracks);  // "level ls|reset"
void registerClipCommands(CommandRegistry& registry, IClips& clips);
void registerClipboardCommands(CommandRegistry& registry, IClipboard& clipboard);  // "copy|cut|paste"
void registerGroupCommands(CommandRegistry& registry, IGroups& groups);
void registerTakeCommands(CommandRegistry& registry, ITakes& takes);  // "take ls|use|rename|rm"
void registerColourCommands(CommandRegistry& registry, ITracks& tracks, IClips& clips);  // "color track|clip"
void registerNoteCommands(CommandRegistry& registry, INotes& notes);
void registerStepCommands(CommandRegistry& registry, IStepClips& steps);  // "step add|row|set|ls"
void registerSamplerCommands(CommandRegistry& registry, ISampler& samplers);  // "sampler add|zone|rm|ls"
void registerInstrumentCommands(CommandRegistry& registry, IInstruments& instruments);  // "inst add|pad|setpad|sfz|set|ls"
void registerStemCommands(CommandRegistry& registry, IStems& stems);  // "stems sep|status|cancel|config"
void registerPluginCommands(CommandRegistry& registry, IPlugins& plugins);
void registerEffectCommands(CommandRegistry& registry, IEffects& effects);  // "fx ls|add|rm|on|off|mv|params|set"
void registerSessionCommands(CommandRegistry& registry, ISession& session, ITransport& transport);  // inclui "stop"
void registerTimbreCommands(CommandRegistry& registry, ITimbres& timbres);  // "timbre ls|show|apply|save|..."
void registerExportCommands(CommandRegistry& registry, IExporter& exporter, ITracks& tracks);
void registerMappingCommands(CommandRegistry& registry, MapRouter& router, ITransport& transport);  // "map|midi|key|recq"
}  // namespace daw
