using _3S.CoDeSys.ActionEditor;
using _3S.CoDeSys.ActionObject;
using _3S.CoDeSys.AutoDeclare;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.ComponentModel;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Messages;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.Core.Options;
using _3S.CoDeSys.IECTextEditor;
using _3S.CoDeSys.ImplementationObject;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.LanguageModelUtilities;
using _3S.CoDeSys.ObjectCommands;
using _3S.CoDeSys.POUEditor;
using _3S.CoDeSys.ProjectCompare;
using _3S.CoDeSys.PropertyView;
using _3S.CoDeSys.SFCObject;
using _3S.CoDeSys.TransitionObject;

namespace _3S.CoDeSys.SFCEditor;

internal class DependencyBag : IDependencyInjectable
{
	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IOnlineManager> OnlineMgrProvider { get; private set; }

	[InjectSpecificInstance("{80b00ace-b8b1-454a-83f8-f96f29308ec6}")]
	public ISingleInstanceProvider<IUndoManager> UndoMgrProvider { get; private set; }

	[InjectSpecificInstance("{5d7540d9-c9d7-42bb-839d-2f5572eb9889}")]
	public ISingleInstanceProvider<IPOUEmbeddedDiffViewer> POUEmbeddedDiffViewerProvider { get; private set; }

	[InjectSpecificInstance("{2901b2c5-e7fe-4c1d-942a-14b41ed5b3f3}")]
	public ISingleInstanceProvider<IPOUEditor> POUEditorProvider { get; private set; }

	[InjectSpecificInstance("{da319510-d724-48b0-8081-eef7095df53d}")]
	public ISingleInstanceProvider<IIntelliSenseBuilder> IntelliSenseBuilderProvider { get; private set; }

	[InjectSpecificInstance("{d2f02edb-8505-46aa-a9fa-c12b12910f74}")]
	public ISingleInstanceProvider<IInputAssistantService> InputAssistantServiceProvider { get; private set; }

	[InjectSpecificInstance("{33bfb6d1-5b33-4642-b31e-25b893a116b5}")]
	public ISingleInstanceProvider<IDiffComparer> SFCElementsComparerProvider { get; private set; }

	[InjectSpecificInstance("{1ee7c440-9107-4e09-917a-e51a7fde07f1}")]
	public ISingleInstanceProvider<IDiffComparer> SFCAttributesComparerProvider { get; private set; }

	[InjectSpecificInstance("{bab5042c-f193-4f33-8783-01175f3b3267}")]
	public ISingleInstanceProvider<ISFCElementFactory2> SFCElementFactoryProvider { get; private set; }

	[InjectSpecificInstance("{ba020298-5c00-4558-8da5-551cff5b4aa9}")]
	public ISingleInstanceProvider<IImplementationObjectFactory> SFCImplementationObjectFactoryProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IObjectManager> ObjectMgrProvider { get; private set; }

	[InjectSpecificInstance("{09f6e846-4a4c-42b7-a18a-fc6b591081d8}")]
	public ISingleInstanceProvider<IArchiveWriter> BinaryArchiveWriterProvider { get; private set; }

	[InjectSpecificInstance("{fc219efa-ad09-425e-9f61-dd7d291245d0}")]
	public ISingleInstanceProvider<IArchiveReader> BinaryArchiveReaderProvider { get; private set; }

	[InjectSpecificInstance("{22c27ae6-4e33-497b-9097-1b46837e4290}")]
	public ISingleInstanceProvider<IAddObjectService> AddObjectServiceProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IMessageStorage2> MessageStorageProvider { get; private set; }

	[InjectSpecificInstance("{6e2568c1-9e75-4f9e-891b-a13cee274f51}")]
	public ISingleInstanceProvider<IAutoDeclareService4> AutoDeclareServiceProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IOptionStorage> OptionStorageProvider { get; private set; }

	[InjectSpecificInstance("{caa263f7-7301-49c4-8777-36d1300afbb5}")]
	public ISingleInstanceProvider<ISingleLineIECTextEditor> SingleLineIECTextEditorProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IEngine> EngineProvider { get; private set; }

	[InjectSpecificInstance("{7c7cb79f-1a93-490b-a445-0323f024bfd1}")]
	public ISingleInstanceProvider<IDiffEngine> DiffEngineProvider { get; private set; }

	[InjectSpecificInstance("{a126f9c1-dbdb-44a6-883b-e40b13e727eb}")]
	public ISingleInstanceProvider<IActionEmbeddedDiffViewer> ActionEmbeddedDiffViewerProvider { get; private set; }

	[InjectSpecificInstance("{cde46cd3-c5a2-409d-91ce-5e74d22f761a}")]
	public ISingleInstanceProvider<IActionEditor> ActionEditorProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<ILanguageModelManager9> LanguageModelMgrProvider { get; private set; }

	[InjectSpecificInstance("{d5cea364-1748-4adb-a309-cc9322b01459}")]
	public ISingleInstanceProvider<ISFCEmbeddedDiffViewer> SFCEmbeddedDiffViewerProvider { get; private set; }

	[InjectSpecificInstance("{2464f36c-faa7-4680-ab6d-44da67ca9035}")]
	public ISingleInstanceProvider<IPropertyViewNodeItemFactory> PropertyViewNodeItemFactoryProvider { get; private set; }

	[InjectSpecificInstance("{8ac092e5-3128-4e26-9e7e-11016c6684f2}")]
	public ISingleInstanceProvider<IActionObject2> ActionObjectProvider { get; private set; }

	[InjectSpecificInstance("{6A58C9AE-B0E2-4127-8D9C-CBFC36A09580}")]
	public ISingleInstanceProvider<IActionObjectDuplicationModeProperty> EmbeddedActionPropertyProvider { get; private set; }

	[InjectSpecificInstance("{B692D244-1E38-4327-8158-14155DCD4996}")]
	public ISingleInstanceProvider<ITransitionObjectDuplicationModeProperty> EmbeddedTransitionPropertyProvider { get; private set; }

	[InjectMultipleInstances(Optional = true)]
	public IMultipleInstancesProvider<IImplementationObjectFactory> ImplementationObjectFactoriesProvider { get; private set; }

	[InjectFrameForm]
	public IWinFormWrapperProxy FrameFormProxy { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IMessageServiceWithKeys2> MessageServiceProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<ILanguageModelUtilities2> LanguageModelUtilitiesProvider { get; private set; }

	[InjectSpecificInstance("{CDF40BA5-FDD6-40E2-A716-BFAFE13599CE}")]
	public ISingleInstanceProvider<ICommonHelper> CommonHelperProvider { get; private set; }

	[InjectSpecificInstance("{8C271C8F-822D-4C2F-846B-AED380B57AC9}")]
	public ISingleInstanceProvider<IEmbeddedObjectsReferenceCollector> SFCEmbeddedObjectsReferenceCollectorProvider { get; private set; }

	public DependencyBag()
	{
		ComponentModel.Singleton.InjectDependencies((IDependencyInjectable)(object)this, GetType());
	}

	public void InjectionComplete()
	{
	}
}
