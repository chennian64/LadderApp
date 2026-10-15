using _3S.CoDeSys.ActionEditor;
using _3S.CoDeSys.AutoDeclare;
using _3S.CoDeSys.Bookmarks;
using _3S.CoDeSys.Breakpoints;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.ComponentModel;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Messages;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.Core.Options;
using _3S.CoDeSys.IECTextEditor;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.LanguageModelUtilities;
using _3S.CoDeSys.MethodEditor;
using _3S.CoDeSys.OnlineUI;
using _3S.CoDeSys.POUEditor;
using _3S.CoDeSys.ProjectCompare;
using _3S.CoDeSys.PropertyEditor;
using _3S.CoDeSys.TransitionEditor;

namespace _3S.CoDeSys.CFCEditor;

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

	[InjectSpecificInstance("{a805b1f1-583b-4b2b-a61f-c70ccf7a4086}")]
	public ISingleInstanceProvider<IPropertyAccessorEmbeddedDiffViewer> PropertyAccessorEmbeddedDiffViewerProvider { get; private set; }

	[InjectSpecificInstance("{b6fb6fda-a458-444f-90cb-87b48fe9bade}")]
	public ISingleInstanceProvider<IPropertyAccessorEditor> PropertyAccessorEditorProvider { get; private set; }

	[InjectSpecificInstance("{da319510-d724-48b0-8081-eef7095df53d}")]
	public ISingleInstanceProvider<IIntelliSenseBuilder> IntelliSenseBuilderProvider { get; private set; }

	[InjectSpecificInstance("{d2f02edb-8505-46aa-a9fa-c12b12910f74}")]
	public ISingleInstanceProvider<IInputAssistantService> InputAssistantServiceProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IObjectManager8> ObjectMgrProvider { get; private set; }

	[InjectSpecificInstance("{09f6e846-4a4c-42b7-a18a-fc6b591081d8}")]
	public ISingleInstanceProvider<IArchiveWriter> BinaryArchiveWriterProvider { get; private set; }

	[InjectSpecificInstance("{fc219efa-ad09-425e-9f61-dd7d291245d0}")]
	public ISingleInstanceProvider<IArchiveReader> BinaryArchiveReaderProvider { get; private set; }

	[InjectSpecificInstance("{781b4faf-2be2-4496-806e-d41836c2828d}")]
	public ISingleInstanceProvider<IChangeForceValueService> ChangeForceValueServiceProvider { get; private set; }

	[InjectSpecificInstance("{39f913be-55a2-4f63-a678-37ebfe9439d7}")]
	public ISingleInstanceProvider<ICFCEmbeddedDiffViewer> CFCEmbeddedDiffViewerProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IMessageStorage2> MessageStorageProvider { get; private set; }

	[InjectSingleInstance(Shared = true, Optional = true)]
	public ISharedSingleInstanceProvider<IBPManager7> BPMgrProvider { get; private set; }

	[InjectSpecificInstance("{6e2568c1-9e75-4f9e-891b-a13cee274f51}")]
	public ISingleInstanceProvider<IAutoDeclareService4> AutoDeclareServiceProvider { get; private set; }

	[InjectSpecificInstance("{7d4e44db-a645-453f-b444-6b8b29a12843}")]
	public ISingleInstanceProvider<IAutoNameServiceProvider> AutoNameServiceProviderProvider { get; private set; }

	[InjectSingleInstance(Shared = true, Optional = true)]
	public ISharedSingleInstanceProvider<IBookmarkManager> BookmarkMgrProvider { get; private set; }

	[InjectSpecificInstance("{d51129f5-df27-4886-99d1-c564d2e2c1f6}")]
	public ISingleInstanceProvider<ICFCElement> CFCInputElementProvider { get; private set; }

	[InjectSpecificInstance("{8d9e2b78-3efe-4fe4-8160-f3a7381ddd8f}")]
	public ISingleInstanceProvider<ICFCElement> CFCOutputElementProvider { get; private set; }

	[InjectSpecificInstance("{f5becf35-b1f3-4274-b411-81d4b63a1516}")]
	public ISingleInstanceProvider<ICFCElement> CFCBoxElementProvider { get; private set; }

	[InjectSpecificInstance("{404fa8fc-32e0-49d9-b784-1152d85ce7b3}")]
	public ISingleInstanceProvider<ICFCElement> CFCJumpElementProvider { get; private set; }

	[InjectSpecificInstance("{0ed44292-0b2c-49ee-b8bf-907ddca2abd0}")]
	public ISingleInstanceProvider<ICFCElement> CFCLabelElementProvider { get; private set; }

	[InjectSpecificInstance("{b3224749-f9d1-4135-a0db-010f406d1105}")]
	public ISingleInstanceProvider<ICFCElement> CFCReturnElementProvider { get; private set; }

	[InjectSpecificInstance("{a4751422-6e5b-4ae2-a4e0-8fff1adc15a8}")]
	public ISingleInstanceProvider<ICFCElement> CFCComposerElementProvider { get; private set; }

	[InjectSpecificInstance("{f7f87748-4e00-446f-a611-911d09ba7bcc}")]
	public ISingleInstanceProvider<ICFCElement> CFCSelectorElementProvider { get; private set; }

	[InjectSpecificInstance("{3487d131-7fd4-48ac-9e99-9e275c3b8ff8}")]
	public ISingleInstanceProvider<ICFCElement> CFCCommentElementProvider { get; private set; }

	[InjectSpecificInstance("{c994f6e0-311a-4a1c-bc38-75fe34892406}")]
	public ISingleInstanceProvider<ICFCPin> CFCInputPinProvider { get; private set; }

	[InjectSpecificInstance("{65582d84-cf18-4ca0-be59-bf5a3d00b8f8}")]
	public ISingleInstanceProvider<ICFCPin> CFCOutputPinProvider { get; private set; }

	[InjectSpecificInstance("{1570565e-4cd5-490e-9211-f9985790d5db}")]
	public ISingleInstanceProvider<ICFCPin> CFCInOutPinProvider { get; private set; }

	[InjectSpecificInstance("{72f2b13f-5349-4a8a-bbe6-2bccf3f42179}")]
	public ISingleInstanceProvider<ICFCText> CFCTextProvider { get; private set; }

	[InjectSpecificInstance("{5ae2e111-ecff-4a21-b647-2d4da63f8db7}")]
	public ISingleInstanceProvider<ICFCConnection> CFCConnectionProvider { get; private set; }

	[InjectSpecificInstance("{16471219-97ce-4580-8682-e60492a6d970}")]
	public ISingleInstanceProvider<ICFCParameter2> CFCParameterProvider { get; private set; }

	[InjectSpecificInstance("{cfa51168-a508-4d4f-a62d-d65bd44a895b}")]
	public ISingleInstanceProvider<ICFCElement> CFCSourceConnectionMarkProvider { get; private set; }

	[InjectSpecificInstance("{9e94943e-4951-4da7-a4e2-1f1bb71a6228}")]
	public ISingleInstanceProvider<ICFCElement> CFCSinkConnectionMarkProvider { get; private set; }

	[InjectSpecificInstance("{ccd3e0f5-8ae3-4237-8d37-0cf1c2d18184}")]
	public ISingleInstanceProvider<ICFCPage> CFCPageProvider { get; private set; }

	[InjectSpecificInstance("{b3e42b54-b8f2-45d3-825d-747f82f244a0}")]
	public ISingleInstanceProvider<ICFCPoint> CFCPointProvider { get; private set; }

	[InjectSpecificInstance("{93c117eb-0884-403b-b01e-28b89f47e041}")]
	public ISingleInstanceProvider<ICFCRoutingConnection2> CFCRoutingConnectionProvider { get; private set; }

	[InjectSpecificInstance("{1e4091d3-6357-4fba-8fcc-88a04e43b957}")]
	public ISingleInstanceProvider<ICFCMonitoringConnection> CFCMonitoringConnectionProvider { get; private set; }

	[InjectSpecificInstance("{5564174a-90b5-40a8-a282-651885bb8e31}")]
	public ISingleInstanceProvider<ICFCItemComparer> CFCItemComparerProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IOptionStorage> OptionStorageProvider { get; private set; }

	[InjectSpecificInstance("{5528e8dc-07d5-49e0-8102-7b034410d973}")]
	public ISingleInstanceProvider<IMethodEmbeddedDiffViewer> MethodEmbeddedDiffViewerProvider { get; private set; }

	[InjectSpecificInstance("{004dcb39-e930-417e-a3a3-560ddf29907c}")]
	public ISingleInstanceProvider<IMethodEditor> MethodEditorProvider { get; private set; }

	[InjectSpecificInstance("{caa263f7-7301-49c4-8777-36d1300afbb5}")]
	public ISingleInstanceProvider<ISingleLineIECTextEditor8> SingleLineIECTextEditorProvider { get; private set; }

	[InjectSpecificInstance("{db2373d1-8b63-4a41-b9f1-460a8ef7f7e0}")]
	public ISingleInstanceProvider<ITransitionEmbeddedDiffViewer> TransitionEmbeddedDiffViewerProvider { get; private set; }

	[InjectSpecificInstance("{8ba0ab49-7356-4680-9a53-1440e4791b04}")]
	public ISingleInstanceProvider<ITransitionEditor> TransitionEditorProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IEngine3> EngineProvider { get; private set; }

	[InjectSpecificInstance("{7c7cb79f-1a93-490b-a445-0323f024bfd1}")]
	public ISingleInstanceProvider<IDiffEngine3> DiffEngineProvider { get; private set; }

	[InjectSpecificInstance("{a126f9c1-dbdb-44a6-883b-e40b13e727eb}")]
	public ISingleInstanceProvider<IActionEmbeddedDiffViewer> ActionEmbeddedDiffViewerProvider { get; private set; }

	[InjectSpecificInstance("{cde46cd3-c5a2-409d-91ce-5e74d22f761a}")]
	public ISingleInstanceProvider<IActionEditor> ActionEditorProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<ILanguageModelManager27> LanguageModelMgrProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<ICompilerVersionManager6> CompilerVersionMgrProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IMessageServiceWithKeys> MessageServiceProvider { get; private set; }

	[InjectFrameForm]
	public IWinFormWrapperProxy FrameFormProxy { get; private set; }

	[InjectMultipleInstances(Optional = true)]
	public IMultipleInstancesProvider<ICFCCustomToolBoxItemProvider> CFCCustomToolBoxItemProvidersProvider { get; private set; }

	[InjectSpecificInstance("{CD57BA20-558B-4b98-96C1-73C6000C3087}")]
	public ISingleInstanceProvider<ICFCItemList> CFCItemListProvider { get; private set; }

	[InjectMultipleInstances(Optional = true, Shared = true)]
	public ISharedMultipleInstancesProvider<ICFCParamaterViewFactory> CFCParamaterViewFactoriesProvider { get; private set; }

	[InjectSpecificInstance("{95738fa6-6255-41b2-a4e7-86210afeb1e9}", Shared = true)]
	public ISharedSingleInstanceProvider<IMonitoringUtilities> MonitoringUtilitiesProvider { get; private set; }

	[InjectSpecificInstance("{C055366B-8234-4C0E-A176-CFCB525A8A88}")]
	public ISingleInstanceProvider<IToolTipService> ToolTipServiceProvider { get; private set; }

	public DependencyBag()
	{
		ComponentModel.Singleton.InjectDependencies((IDependencyInjectable)(object)this, GetType());
	}

	public void InjectionComplete()
	{
	}
}
