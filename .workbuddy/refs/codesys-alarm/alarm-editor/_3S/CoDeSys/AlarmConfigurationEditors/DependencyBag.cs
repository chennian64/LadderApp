using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.ComponentModel;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Messages;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.Core.Options;
using _3S.CoDeSys.IECTextEditor;
using _3S.CoDeSys.ImagePool;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.ObjectManagerUtilities;
using _3S.CoDeSys.ProjectCompare;
using _3S.CoDeSys.RuntimeStorage;
using _3S.CoDeSys.TextList;

namespace _3S.CoDeSys.AlarmConfigurationEditors;

internal class DependencyBag : IDependencyInjectable
{
	[InjectFrameForm]
	public IWinFormWrapperProxy FrameFormProxy { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IOnlineManager> OnlineMgrProvider { get; private set; }

	[InjectSpecificInstance("{80b00ace-b8b1-454a-83f8-f96f29308ec6}")]
	public ISingleInstanceProvider<IUndoManager> UndoMgrProvider { get; private set; }

	[InjectSpecificInstance("{9fa073fa-1519-4c3e-9695-624712fc4c88}")]
	public ISingleInstanceProvider<IImagePoolSearcher> ImagePoolSearcherProvider { get; private set; }

	[InjectSpecificInstance("{a9848e75-e58c-4755-84b1-f669bae221d1}")]
	public ISingleInstanceProvider<ITreeTableViewEditor> ImagePoolItemTreeTableViewEditorProvider { get; private set; }

	[InjectSpecificInstance("{6513193d-388d-4581-8dac-35ae89fddde9}")]
	public ISingleInstanceProvider<ITreeTableViewRenderer> ImagePoolItemTreeTableViewRendererProvider { get; private set; }

	[InjectSpecificInstance("{f6838bcd-cae1-4578-823f-8ce0b12bd9c2}", Shared = true)]
	public ISharedSingleInstanceProvider<IEditorPositionCalculator2> EditorPositionCalculatorProvider { get; private set; }

	[InjectSpecificInstance("{84255286-54ec-4629-81d9-97ce65442b29}")]
	public ISingleInstanceProvider<INullableColor> NullableColorProvider { get; private set; }

	[InjectSpecificInstance("{24db3d30-991e-4330-9002-3d2815bba445}")]
	public ISingleInstanceProvider<IAlarm> AlarmProvider { get; private set; }

	[InjectSpecificInstance("{a8ea5042-02a0-4953-8709-91e7bf1b297e}", Shared = true)]
	public ISharedSingleInstanceProvider<IAlarmNotificationActionFactory> AlarmNotificationActionFactoryProvider { get; private set; }

	[InjectSpecificInstance("{c36504b4-199a-4042-b83a-0b400253c98a}", Shared = true)]
	public ISharedSingleInstanceProvider<IAlarmStateGraphFactory> AlarmStateGraphFactoryProvider { get; private set; }

	[InjectSpecificInstance("{64bf5f12-0bf6-4934-8be1-bc454db759eb}")]
	public ISingleInstanceProvider<IStorageSizeLimit> StorageSizeLimitProvider { get; private set; }

	[InjectSpecificInstance("{9ee2fb53-ba71-45d8-b2ad-edfd743d1513}", Shared = true)]
	public ISharedSingleInstanceProvider<ICallNotifiable> CallNotifiableProvider { get; private set; }

	[InjectSpecificInstance("{9a525753-9044-4495-96c0-d18f11279ae1}")]
	public ISingleInstanceProvider<IAlarmNotifiableFactory> AlarmNotifiableFactoryProvider { get; private set; }

	[InjectSpecificInstance("{74597755-018f-4257-a457-2c597f62cf72}")]
	public ISingleInstanceProvider<IDisplayOptions> DisplayOptionsProvider { get; private set; }

	[InjectSpecificInstance("{09113b45-acb8-4910-8acd-1982334b8ce4}")]
	public ISingleInstanceProvider<ICountRecordsLimit> CountRecordsLimitProvider { get; private set; }

	[InjectSpecificInstance("{928b4c89-ef73-4200-a9a5-3c2743ceb8b1}")]
	public ISingleInstanceProvider<IFileLimit> NoLimitProvider { get; private set; }

	[InjectSpecificInstance("{bd753d0c-3c05-4556-b207-52f8328abd82}")]
	public ISingleInstanceProvider<IObservationTypeFactory> ObservationTypeFactoryProvider { get; private set; }

	[InjectSpecificInstance("{d21a3fc9-711a-4446-bc4f-afdb13d4d084}")]
	public ISingleInstanceProvider<IPOUsInputAssistantCategory> POUsInputAssistantCategoryProvider { get; private set; }

	[InjectSpecificInstance("{f769cd81-01ce-4a23-b68f-9da743f87fd5}")]
	public ISingleInstanceProvider<IVariablesInputAssistantCategory> VariablesInputAssistantCategoryProvider { get; private set; }

	[InjectSpecificInstance("{8ce8ae5c-8702-49e1-b826-77e806a95c31}")]
	public ISingleInstanceProvider<ISTImplementationKeywordsInputAssistantCategory> STImplementationKeywordsInputAssistantCategoryProvider { get; private set; }

	[InjectSpecificInstance("{8b56a3e9-657d-4547-831f-fd3f143d9031}")]
	public ISingleInstanceProvider<IConversionOperatorsInputAssistantCategory> ConversionOperatorsInputAssistantCategoryProvider { get; private set; }

	[InjectSpecificInstance("{da319510-d724-48b0-8081-eef7095df53d}")]
	public ISingleInstanceProvider<IIntelliSenseBuilder> IntelliSenseBuilderProvider { get; private set; }

	[InjectSpecificInstance("{d2f02edb-8505-46aa-a9fa-c12b12910f74}")]
	public ISingleInstanceProvider<IInputAssistantService> InputAssistantServiceProvider { get; private set; }

	[InjectSpecificInstance("{41892ae0-6612-4007-9931-dd544013765f}", Shared = true)]
	public ISharedSingleInstanceProvider<IObjectManagerUtilities3> ObjectMgrUtilitiesProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IObjectManager8> ObjectMgrProvider { get; private set; }

	[InjectSpecificInstance("{09f6e846-4a4c-42b7-a18a-fc6b591081d8}")]
	public ISingleInstanceProvider<IArchiveWriter> BinaryArchiveWriterProvider { get; private set; }

	[InjectSpecificInstance("{fc219efa-ad09-425e-9f61-dd7d291245d0}")]
	public ISingleInstanceProvider<IArchiveReader> BinaryArchiveReaderProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IMessageStorage> MessageStorageProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IOptionStorage> OptionStorageProvider { get; private set; }

	[InjectSpecificInstance("{caa263f7-7301-49c4-8777-36d1300afbb5}")]
	public ISingleInstanceProvider<ISingleLineIECTextEditor> SingleLineIECTextEditorProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<ITextListObjectChangeNotifier> TextListObjectChangeNotifierProvider { get; private set; }

	[InjectSpecificInstance("{53da1be7-ad25-47c3-b0e8-e26286dad2e0}")]
	public ISingleInstanceProvider<ITextListRow> TextListRowProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IEngine> EngineProvider { get; private set; }

	[InjectSpecificInstance("{4ab31b8f-5888-43b3-ae11-04940adfb1aa}")]
	public ISingleInstanceProvider<IDiffGenericViewer> GenericDiffViewProvider { get; private set; }

	[InjectSpecificInstance("{4f50d56b-3093-4c7b-840b-5a0f4c5ac66e}")]
	public ISingleInstanceProvider<IDiffGenericModificationsTable> DiffModificationsTableProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<ILanguageModelManager9> LanguageModelMgrProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IMessageServiceWithKeys> MessageServiceProvider { get; private set; }

	[InjectSpecificInstance("{2bef0454-1bd3-412a-ac2c-af0f31dbc40f}")]
	public ISingleInstanceProvider<ITextListObject> TextListObjectProvider { get; private set; }

	public DependencyBag()
	{
		ComponentModel.Singleton.InjectDependencies((IDependencyInjectable)(object)this, GetType());
	}

	public void InjectionComplete()
	{
	}
}
