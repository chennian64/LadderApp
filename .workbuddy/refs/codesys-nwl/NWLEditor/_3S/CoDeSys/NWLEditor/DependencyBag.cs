using _3S.CoDeSys.ActionEditor;
using _3S.CoDeSys.ActionObject;
using _3S.CoDeSys.AutoDeclare;
using _3S.CoDeSys.Bookmarks;
using _3S.CoDeSys.Breakpoints;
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
using _3S.CoDeSys.LibManObject;
using _3S.CoDeSys.MethodEditor;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.OnlineUI;
using _3S.CoDeSys.POUEditor;
using _3S.CoDeSys.ProjectCompare;
using _3S.CoDeSys.ProjectLocalization;
using _3S.CoDeSys.PropertyEditor;
using _3S.CoDeSys.TransitionEditor;

namespace _3S.CoDeSys.NWLEditor;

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

	[InjectSpecificInstance("{4ab2883e-bb1c-481b-99d3-6358597ae9cf}")]
	public ISingleInstanceProvider<IStructuredTypesInputAssistantCategory> StructuredTypesInputAssistantCategoryProvider { get; private set; }

	[InjectSpecificInstance("{d21a3fc9-711a-4446-bc4f-afdb13d4d084}")]
	public ISingleInstanceProvider<IPOUsInputAssistantCategory> POUsInputAssistantCategoryProvider { get; private set; }

	[InjectSpecificInstance("{f769cd81-01ce-4a23-b68f-9da743f87fd5}")]
	public ISingleInstanceProvider<IVariablesInputAssistantCategory> VariablesInputAssistantCategoryProvider { get; private set; }

	[InjectSpecificInstance("{b06828cd-f400-4f26-ab61-ee945b3e0264}")]
	public ISingleInstanceProvider<IInstanceCallsInputAssistantCategory> InstanceCallsInputAssistantCategoryProvider { get; private set; }

	[InjectSpecificInstance("{e7dfc9ae-9817-4776-9a1e-f43144a8e782}")]
	public ISingleInstanceProvider<IFBDImplementationKeywordsInputAssistantCategory> FBDImplementationKeywordsInputAssistantCategoryProvider { get; private set; }

	[InjectSpecificInstance("{471b4ecf-a3dc-4207-bdfb-164d67de8a3b}")]
	public ISingleInstanceProvider<IILImplementationKeywordsInputAssistantCategory> ILImplementationKeywordsInputAssistantCategoryProvider { get; private set; }

	[InjectSpecificInstance("{8b56a3e9-657d-4547-831f-fd3f143d9031}")]
	public ISingleInstanceProvider<IConversionOperatorsInputAssistantCategory> ConversionOperatorsInputAssistantCategoryProvider { get; private set; }

	[InjectSpecificInstance("{491054f1-852b-4fbe-b724-c1f05ae81b9e}")]
	public ISingleInstanceProvider<ILabelsInputAssistantCategory> LabelsInputAssistantCategoryProvider { get; private set; }

	[InjectSpecificInstance("{da319510-d724-48b0-8081-eef7095df53d}")]
	public ISingleInstanceProvider<IIntelliSenseBuilder> IntelliSenseBuilderProvider { get; private set; }

	[InjectSpecificInstance("{d2f02edb-8505-46aa-a9fa-c12b12910f74}")]
	public ISingleInstanceProvider<IInputAssistantService> InputAssistantServiceProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IObjectManager8> ObjectMgrProvider { get; private set; }

	[InjectSpecificInstance("{81297157-7ec9-45ce-845e-84cab2b88ade}")]
	public ISingleInstanceProvider<IMetaObject> MetaObjectProvider { get; private set; }

	[InjectSpecificInstance("{09f6e846-4a4c-42b7-a18a-fc6b591081d8}")]
	public ISingleInstanceProvider<IArchiveWriter> BinaryArchiveWriterProvider { get; private set; }

	[InjectSpecificInstance("{fc219efa-ad09-425e-9f61-dd7d291245d0}")]
	public ISingleInstanceProvider<IArchiveReader> BinaryArchiveReaderProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<ILibraryLoader6> LibraryLoaderProvider { get; private set; }

	[InjectSpecificInstance("{781b4faf-2be2-4496-806e-d41836c2828d}")]
	public ISingleInstanceProvider<IChangeForceValueService> ChangeForceValueServiceProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IMessageStorage2> MessageStorageProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IBPManager> BPMgrProvider { get; private set; }

	[InjectSpecificInstance("{6e2568c1-9e75-4f9e-891b-a13cee274f51}")]
	public ISingleInstanceProvider<IAutoDeclareService4> AutoDeclareServiceProvider { get; private set; }

	[InjectSpecificInstance("{7d4e44db-a645-453f-b444-6b8b29a12843}", Optional = true)]
	public ISingleInstanceProvider<IAutoNameServiceProvider> AutoNameServiceProviderProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IBookmarkManager> BookmarkMgrProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IOptionStorage> OptionStorageProvider { get; private set; }

	[InjectSpecificInstance("{3f622f30-a2d9-4440-a523-8b3fc1eabdf6}")]
	public ISingleInstanceProvider<INWLEmbeddedDiffViewer> NWLEmbeddedDiffViewerProvider { get; private set; }

	[InjectSpecificInstance("{8ac092e5-3128-4e26-9e7e-11016c6684f2}")]
	public ISingleInstanceProvider<IActionObject2> ActionObjectProvider { get; private set; }

	[InjectSpecificInstance("{5528e8dc-07d5-49e0-8102-7b034410d973}")]
	public ISingleInstanceProvider<IMethodEmbeddedDiffViewer> MethodEmbeddedDiffViewerProvider { get; private set; }

	[InjectSpecificInstance("{004dcb39-e930-417e-a3a3-560ddf29907c}")]
	public ISingleInstanceProvider<IMethodEditor> MethodEditorProvider { get; private set; }

	[InjectSpecificInstance("{caa263f7-7301-49c4-8777-36d1300afbb5}")]
	public ISingleInstanceProvider<ISingleLineIECTextEditor2> SingleLineIECTextEditorProvider { get; private set; }

	[InjectSpecificInstance("{92eabb95-1c9a-4b26-9012-3d9e8a470be5}")]
	public ISingleInstanceProvider<IIECTextEditor> IECTextEditorProvider { get; private set; }

	[InjectSpecificInstance("{db2373d1-8b63-4a41-b9f1-460a8ef7f7e0}")]
	public ISingleInstanceProvider<ITransitionEmbeddedDiffViewer> TransitionEmbeddedDiffViewerProvider { get; private set; }

	[InjectSpecificInstance("{8ba0ab49-7356-4680-9a53-1440e4791b04}")]
	public ISingleInstanceProvider<ITransitionEditor> TransitionEditorProvider { get; private set; }

	[InjectSpecificInstance("{eccdb23a-37fb-4d91-ac87-b5113fca7988}")]
	public ISingleInstanceProvider<INWLDiffComparer> NWLItemsComparerProvider { get; private set; }

	[InjectSpecificInstance("{c9b2f165-48a2-4a45-8326-3952d8a3d708}")]
	public ISingleInstanceProvider<IOperand> OperandProvider { get; private set; }

	[InjectSpecificInstance("{6a53a656-0ed2-439d-9798-f11da86e9f5e}")]
	public ISingleInstanceProvider<IILStatement> ILStatementProvider { get; private set; }

	[InjectSpecificInstance("{9de7f100-1b87-424c-a62e-45b0cfc85ed2}")]
	public ISingleInstanceProvider<IBoxTreeOperand> BoxTreeOperandProvider { get; private set; }

	[InjectSpecificInstance("{9873c309-1f09-4ebf-9078-42d8057ef11b}")]
	public ISingleInstanceProvider<IBoxTreeAssign> BoxTreeAssignProvider { get; private set; }

	[InjectSpecificInstance("{5f9848d3-568d-4cc5-9e31-8e28e9607ff1}")]
	public ISingleInstanceProvider<IBoxTreeTerminator> BoxTreeTerminatorProvider { get; private set; }

	[InjectSpecificInstance("{acfc6f68-8e3a-4af5-bf81-3dd512095a46}")]
	public ISingleInstanceProvider<IBoxTreeBox2> BoxTreeBoxProvider { get; private set; }

	[InjectSpecificInstance("{827b9ec2-2032-40da-9f4e-7670ca2d55a8}")]
	public ISingleInstanceProvider<IBoxTreeParallel> BoxTreeParallelProvider { get; private set; }

	[InjectSpecificInstance("{b1d55618-017c-4bc5-990a-55c2f27d9d3a}")]
	public ISingleInstanceProvider<IBoxTreeDemux> BoxTreeDemuxProvider { get; private set; }

	[InjectSpecificInstance("{d9a99d73-b633-47db-b876-a752acb25871}")]
	public ISingleInstanceProvider<INetwork> NetworkProvider { get; private set; }

	[InjectSpecificInstance("{16114a4a-45cc-4888-a6e3-858c45812c30}")]
	public ISingleInstanceProvider<INWLElementExplorer> ElementExplorerProvider { get; private set; }

	[InjectSpecificInstance("{25e509de-33d4-4447-93f8-c9e4ea381c8b}")]
	public ISingleInstanceProvider<INWLImplementationObject> NWLImplementationObjectProvider { get; private set; }

	[InjectSpecificInstance("{98e55d15-1f78-43bc-9754-98ec543e8a38}")]
	public ISingleInstanceProvider<ISnippet6> SnippetHelperProvider { get; private set; }

	[InjectSpecificInstance("{476e7a2e-5867-46df-86b3-c12a944bcddc}")]
	public ISingleInstanceProvider<INWLTypeProvider> TypeProviderProvider { get; private set; }

	[InjectSpecificInstance("{b2131366-6917-4304-87a9-64c0585560a8}")]
	public ISingleInstanceProvider<ISTSnippet> STSnippetProvider { get; private set; }

	[InjectSpecificInstance("{eef6a9e6-ac19-4cd9-a857-3aa854bba421}")]
	public ISingleInstanceProvider<INWLChecker> GeneralNWLCheckerProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IEngine3> EngineProvider { get; private set; }

	[InjectSpecificInstance("{bb638ad5-b61d-4e5e-af2a-c68e0100bfeb}", Optional = true)]
	public ISingleInstanceProvider<IGenericInterfaceExtensionProvider> GenericInterfaceExtensionProviderImplProvider { get; private set; }

	[InjectSpecificInstance("{7c7cb79f-1a93-490b-a445-0323f024bfd1}")]
	public ISingleInstanceProvider<IDiffEngine> DiffEngineProvider { get; private set; }

	[InjectSpecificInstance("{a126f9c1-dbdb-44a6-883b-e40b13e727eb}")]
	public ISingleInstanceProvider<IActionEmbeddedDiffViewer> ActionEmbeddedDiffViewerProvider { get; private set; }

	[InjectSpecificInstance("{cde46cd3-c5a2-409d-91ce-5e74d22f761a}")]
	public ISingleInstanceProvider<IActionEditor> ActionEditorProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<ILanguageModelManager27> LanguageModelMgrProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<ICompilerVersionManager6> CompilerVersionMgrProvider { get; private set; }

	[InjectFrameForm]
	public IWinFormWrapperProxy FrameFormProxy { get; private set; }

	[InjectMultipleInstances(Shared = true, Optional = true)]
	public ISharedMultipleInstancesProvider<IHiddenObjectAdorner> HiddenObjectAdornersProvider { get; private set; }

	[InjectSpecificInstance("{C055366B-8234-4C0E-A176-CFCB525A8A88}")]
	public ISingleInstanceProvider<IToolTipService> ToolTipServiceProvider { get; private set; }

	[InjectSingleInstance(Shared = true, Optional = true)]
	public ISharedSingleInstanceProvider<ILocalizationManager> LocalizationManagerProvider { get; private set; }

	public DependencyBag()
	{
		ComponentModel.Singleton.InjectDependencies((IDependencyInjectable)(object)this, GetType());
	}

	public void InjectionComplete()
	{
	}
}
