using System;
using System.Collections.Generic;
using _3S.CoDeSys.ActionEditor;
using _3S.CoDeSys.ActionObject;
using _3S.CoDeSys.AutoDeclare;
using _3S.CoDeSys.Bookmarks;
using _3S.CoDeSys.Breakpoints;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Messages;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.Core.Options;
using _3S.CoDeSys.Core.Views;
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

internal static class APEnvironment
{
	private static Lazy<DependencyBag> s_bag = new Lazy<DependencyBag>(() => new DependencyBag());

	public static IWinFormWrapper FrameForm => s_bag.Value.FrameFormProxy.FrameForm;

	public static IOnlineManager OnlineMgr => s_bag.Value.OnlineMgrProvider.Value;

	public static IObjectManager8 ObjectMgr => s_bag.Value.ObjectMgrProvider.Value;

	public static ILibraryLoader6 LibraryLoader => s_bag.Value.LibraryLoaderProvider.Value;

	public static IMessageStorage2 MessageStorage => s_bag.Value.MessageStorageProvider.Value;

	public static IBPManager BPMgr => s_bag.Value.BPMgrProvider.Value;

	public static IBookmarkManager BookmarkMgr => s_bag.Value.BookmarkMgrProvider.Value;

	public static IOptionStorage OptionStorage => s_bag.Value.OptionStorageProvider.Value;

	public static IEngine3 Engine => s_bag.Value.EngineProvider.Value;

	public static ILanguageModelManager27 LanguageModelMgr => s_bag.Value.LanguageModelMgrProvider.Value;

	public static ICompilerVersionManager6 CompilerVersionMgr => s_bag.Value.CompilerVersionMgrProvider.Value;

	public static IEnumerable<IHiddenObjectAdorner> HiddenObjectAdorners => s_bag.Value.HiddenObjectAdornersProvider.Value;

	public static ILocalizationManager LocalizationManagerOrNull => s_bag.Value.LocalizationManagerProvider.Value;

	public static IUndoManager CreateUndoMgr()
	{
		return s_bag.Value.UndoMgrProvider.Create();
	}

	public static IPOUEmbeddedDiffViewer CreatePOUEmbeddedDiffViewer()
	{
		return s_bag.Value.POUEmbeddedDiffViewerProvider.Create();
	}

	public static IPOUEditor CreatePOUEditor()
	{
		return s_bag.Value.POUEditorProvider.Create();
	}

	public static IPropertyAccessorEmbeddedDiffViewer CreatePropertyAccessorEmbeddedDiffViewer()
	{
		return s_bag.Value.PropertyAccessorEmbeddedDiffViewerProvider.Create();
	}

	public static IPropertyAccessorEditor CreatePropertyAccessorEditor()
	{
		return s_bag.Value.PropertyAccessorEditorProvider.Create();
	}

	public static IStructuredTypesInputAssistantCategory CreateStructuredTypesInputAssistantCategory()
	{
		return s_bag.Value.StructuredTypesInputAssistantCategoryProvider.Create();
	}

	public static IPOUsInputAssistantCategory CreatePOUsInputAssistantCategory()
	{
		return s_bag.Value.POUsInputAssistantCategoryProvider.Create();
	}

	public static IVariablesInputAssistantCategory CreateVariablesInputAssistantCategory()
	{
		return s_bag.Value.VariablesInputAssistantCategoryProvider.Create();
	}

	public static IInstanceCallsInputAssistantCategory CreateInstanceCallsInputAssistantCategory()
	{
		return s_bag.Value.InstanceCallsInputAssistantCategoryProvider.Create();
	}

	public static IFBDImplementationKeywordsInputAssistantCategory CreateFBDImplementationKeywordsInputAssistantCategory()
	{
		return s_bag.Value.FBDImplementationKeywordsInputAssistantCategoryProvider.Create();
	}

	public static IILImplementationKeywordsInputAssistantCategory CreateILImplementationKeywordsInputAssistantCategory()
	{
		return s_bag.Value.ILImplementationKeywordsInputAssistantCategoryProvider.Create();
	}

	public static IConversionOperatorsInputAssistantCategory CreateConversionOperatorsInputAssistantCategory()
	{
		return s_bag.Value.ConversionOperatorsInputAssistantCategoryProvider.Create();
	}

	public static ILabelsInputAssistantCategory CreateLabelsInputAssistantCategory()
	{
		return s_bag.Value.LabelsInputAssistantCategoryProvider.Create();
	}

	public static IIntelliSenseBuilder CreateIntelliSenseBuilder()
	{
		return s_bag.Value.IntelliSenseBuilderProvider.Create();
	}

	public static IInputAssistantService CreateInputAssistantService()
	{
		return s_bag.Value.InputAssistantServiceProvider.Create();
	}

	public static IMetaObject CreateMetaObject()
	{
		return s_bag.Value.MetaObjectProvider.Create();
	}

	public static IArchiveWriter CreateBinaryArchiveWriter()
	{
		return s_bag.Value.BinaryArchiveWriterProvider.Create();
	}

	public static IArchiveReader CreateBinaryArchiveReader()
	{
		return s_bag.Value.BinaryArchiveReaderProvider.Create();
	}

	public static IChangeForceValueService CreateChangeForceValueService()
	{
		return s_bag.Value.ChangeForceValueServiceProvider.Create();
	}

	public static IAutoDeclareService4 CreateAutoDeclareService()
	{
		return s_bag.Value.AutoDeclareServiceProvider.Create();
	}

	public static IAutoNameServiceProvider TryCreateAutoNameServiceProvider()
	{
		return s_bag.Value.AutoNameServiceProviderProvider.Create();
	}

	public static INWLEmbeddedDiffViewer CreateNWLEmbeddedDiffViewer()
	{
		return s_bag.Value.NWLEmbeddedDiffViewerProvider.Create();
	}

	public static IActionObject2 CreateActionObject()
	{
		return s_bag.Value.ActionObjectProvider.Create();
	}

	public static IMethodEmbeddedDiffViewer CreateMethodEmbeddedDiffViewer()
	{
		return s_bag.Value.MethodEmbeddedDiffViewerProvider.Create();
	}

	public static IMethodEditor CreateMethodEditor()
	{
		return s_bag.Value.MethodEditorProvider.Create();
	}

	public static ISingleLineIECTextEditor2 CreateSingleLineIECTextEditor()
	{
		return s_bag.Value.SingleLineIECTextEditorProvider.Create();
	}

	public static IIECTextEditor CreateIECTextEditor()
	{
		return s_bag.Value.IECTextEditorProvider.Create();
	}

	public static ITransitionEmbeddedDiffViewer CreateTransitionEmbeddedDiffViewer()
	{
		return s_bag.Value.TransitionEmbeddedDiffViewerProvider.Create();
	}

	public static ITransitionEditor CreateTransitionEditor()
	{
		return s_bag.Value.TransitionEditorProvider.Create();
	}

	public static INWLDiffComparer CreateNWLItemsComparer()
	{
		return s_bag.Value.NWLItemsComparerProvider.Create();
	}

	public static IOperand CreateOperand()
	{
		return s_bag.Value.OperandProvider.Create();
	}

	public static IILStatement CreateILStatement()
	{
		return s_bag.Value.ILStatementProvider.Create();
	}

	public static IBoxTreeOperand CreateBoxTreeOperand()
	{
		return s_bag.Value.BoxTreeOperandProvider.Create();
	}

	public static IBoxTreeAssign CreateBoxTreeAssign()
	{
		return s_bag.Value.BoxTreeAssignProvider.Create();
	}

	public static IBoxTreeTerminator CreateBoxTreeTerminator()
	{
		return s_bag.Value.BoxTreeTerminatorProvider.Create();
	}

	public static IBoxTreeBox2 CreateBoxTreeBox()
	{
		return s_bag.Value.BoxTreeBoxProvider.Create();
	}

	public static IBoxTreeParallel CreateBoxTreeParallel()
	{
		return s_bag.Value.BoxTreeParallelProvider.Create();
	}

	public static IBoxTreeDemux CreateBoxTreeDemux()
	{
		return s_bag.Value.BoxTreeDemuxProvider.Create();
	}

	public static INetwork CreateNetwork()
	{
		return s_bag.Value.NetworkProvider.Create();
	}

	public static INWLElementExplorer CreateElementExplorer()
	{
		return s_bag.Value.ElementExplorerProvider.Create();
	}

	public static INWLImplementationObject CreateNWLImplementationObject()
	{
		return s_bag.Value.NWLImplementationObjectProvider.Create();
	}

	public static ISnippet6 CreateSnippetHelper()
	{
		return s_bag.Value.SnippetHelperProvider.Create();
	}

	public static INWLTypeProvider CreateTypeProvider()
	{
		return s_bag.Value.TypeProviderProvider.Create();
	}

	public static ISTSnippet CreateSTSnippet()
	{
		return s_bag.Value.STSnippetProvider.Create();
	}

	public static INWLChecker CreateGeneralNWLChecker()
	{
		return s_bag.Value.GeneralNWLCheckerProvider.Create();
	}

	public static IGenericInterfaceExtensionProvider TryCreateGenericInterfaceExtensionProviderImpl()
	{
		return s_bag.Value.GenericInterfaceExtensionProviderImplProvider.Create();
	}

	public static IDiffEngine CreateDiffEngine()
	{
		return s_bag.Value.DiffEngineProvider.Create();
	}

	public static IActionEmbeddedDiffViewer CreateActionEmbeddedDiffViewer()
	{
		return s_bag.Value.ActionEmbeddedDiffViewerProvider.Create();
	}

	public static IActionEditor CreateActionEditor()
	{
		return s_bag.Value.ActionEditorProvider.Create();
	}

	public static IToolTipService CreateToolTipService()
	{
		return s_bag.Value.ToolTipServiceProvider.Create();
	}
}
