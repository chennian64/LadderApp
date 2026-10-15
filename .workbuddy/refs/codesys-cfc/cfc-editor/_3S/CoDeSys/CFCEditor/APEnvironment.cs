using System;
using System.Collections.Generic;
using _3S.CoDeSys.ActionEditor;
using _3S.CoDeSys.AutoDeclare;
using _3S.CoDeSys.Bookmarks;
using _3S.CoDeSys.Breakpoints;
using _3S.CoDeSys.CFCObject;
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
using _3S.CoDeSys.MethodEditor;
using _3S.CoDeSys.OnlineUI;
using _3S.CoDeSys.POUEditor;
using _3S.CoDeSys.ProjectCompare;
using _3S.CoDeSys.PropertyEditor;
using _3S.CoDeSys.TransitionEditor;

namespace _3S.CoDeSys.CFCEditor;

internal static class APEnvironment
{
	private static Lazy<DependencyBag> s_bag = new Lazy<DependencyBag>(() => new DependencyBag());

	public static IMessageServiceWithKeys MessageService => s_bag.Value.MessageServiceProvider.Value;

	public static IWinFormWrapper FrameForm => s_bag.Value.FrameFormProxy.FrameForm;

	public static IOnlineManager OnlineMgr => s_bag.Value.OnlineMgrProvider.Value;

	public static IObjectManager8 ObjectMgr => s_bag.Value.ObjectMgrProvider.Value;

	public static IMessageStorage2 MessageStorage => s_bag.Value.MessageStorageProvider.Value;

	public static IBPManager7 BPMgrOrNull => s_bag.Value.BPMgrProvider.Value;

	public static IBookmarkManager BookmarkMgrOrNull => s_bag.Value.BookmarkMgrProvider.Value;

	public static Guid CFCInputElementTypeGuid => s_bag.Value.CFCInputElementProvider.TypeGuid;

	public static Guid CFCOutputElementTypeGuid => s_bag.Value.CFCOutputElementProvider.TypeGuid;

	public static Guid CFCBoxElementTypeGuid => s_bag.Value.CFCBoxElementProvider.TypeGuid;

	public static Guid CFCJumpElementTypeGuid => s_bag.Value.CFCJumpElementProvider.TypeGuid;

	public static Guid CFCLabelElementTypeGuid => s_bag.Value.CFCLabelElementProvider.TypeGuid;

	public static Guid CFCReturnElementTypeGuid => s_bag.Value.CFCReturnElementProvider.TypeGuid;

	public static Guid CFCComposerElementTypeGuid => s_bag.Value.CFCComposerElementProvider.TypeGuid;

	public static Guid CFCSelectorElementTypeGuid => s_bag.Value.CFCSelectorElementProvider.TypeGuid;

	public static Guid CFCCommentElementTypeGuid => s_bag.Value.CFCCommentElementProvider.TypeGuid;

	public static Guid CFCSourceConnectionMarkTypeGuid => s_bag.Value.CFCSourceConnectionMarkProvider.TypeGuid;

	public static Guid CFCSinkConnectionMarkTypeGuid => s_bag.Value.CFCSinkConnectionMarkProvider.TypeGuid;

	public static IOptionStorage OptionStorage => s_bag.Value.OptionStorageProvider.Value;

	public static IEngine3 Engine => s_bag.Value.EngineProvider.Value;

	public static ILanguageModelManager27 LanguageModelMgr => s_bag.Value.LanguageModelMgrProvider.Value;

	public static ICompilerVersionManager6 CompilerVersionMgr => s_bag.Value.CompilerVersionMgrProvider.Value;

	public static IEnumerable<ICFCParamaterViewFactory> CFCParamaterViewFactories => s_bag.Value.CFCParamaterViewFactoriesProvider.Value;

	public static IMonitoringUtilities MonitoringUtilities => s_bag.Value.MonitoringUtilitiesProvider.Value;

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

	public static IIntelliSenseBuilder CreateIntelliSenseBuilder()
	{
		return s_bag.Value.IntelliSenseBuilderProvider.Create();
	}

	public static IInputAssistantService CreateInputAssistantService()
	{
		return s_bag.Value.InputAssistantServiceProvider.Create();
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

	public static ICFCEmbeddedDiffViewer CreateCFCEmbeddedDiffViewer()
	{
		return s_bag.Value.CFCEmbeddedDiffViewerProvider.Create();
	}

	public static IAutoDeclareService4 CreateAutoDeclareService()
	{
		return s_bag.Value.AutoDeclareServiceProvider.Create();
	}

	public static IAutoNameServiceProvider CreateAutoNameServiceProvider()
	{
		return s_bag.Value.AutoNameServiceProviderProvider.Create();
	}

	public static ICFCElement CreateCFCInputElement()
	{
		return s_bag.Value.CFCInputElementProvider.Create();
	}

	public static ICFCElement CreateCFCOutputElement()
	{
		return s_bag.Value.CFCOutputElementProvider.Create();
	}

	public static ICFCElement CreateCFCBoxElement()
	{
		return s_bag.Value.CFCBoxElementProvider.Create();
	}

	public static ICFCElement CreateCFCJumpElement()
	{
		return s_bag.Value.CFCJumpElementProvider.Create();
	}

	public static ICFCElement CreateCFCLabelElement()
	{
		return s_bag.Value.CFCLabelElementProvider.Create();
	}

	public static ICFCElement CreateCFCReturnElement()
	{
		return s_bag.Value.CFCReturnElementProvider.Create();
	}

	public static ICFCElement CreateCFCComposerElement()
	{
		return s_bag.Value.CFCComposerElementProvider.Create();
	}

	public static ICFCElement CreateCFCSelectorElement()
	{
		return s_bag.Value.CFCSelectorElementProvider.Create();
	}

	public static ICFCElement CreateCFCCommentElement()
	{
		return s_bag.Value.CFCCommentElementProvider.Create();
	}

	public static ICFCPin CreateCFCInputPin()
	{
		return s_bag.Value.CFCInputPinProvider.Create();
	}

	public static ICFCPin CreateCFCOutputPin()
	{
		return s_bag.Value.CFCOutputPinProvider.Create();
	}

	public static ICFCPin CreateCFCInOutPin()
	{
		return s_bag.Value.CFCInOutPinProvider.Create();
	}

	public static ICFCText CreateCFCText()
	{
		return s_bag.Value.CFCTextProvider.Create();
	}

	public static ICFCConnection CreateCFCConnection()
	{
		return s_bag.Value.CFCConnectionProvider.Create();
	}

	public static ICFCParameter2 CreateCFCParameter()
	{
		return s_bag.Value.CFCParameterProvider.Create();
	}

	public static ICFCElement CreateCFCSourceConnectionMark()
	{
		return s_bag.Value.CFCSourceConnectionMarkProvider.Create();
	}

	public static ICFCElement CreateCFCSinkConnectionMark()
	{
		return s_bag.Value.CFCSinkConnectionMarkProvider.Create();
	}

	public static ICFCPage CreateCFCPage()
	{
		return s_bag.Value.CFCPageProvider.Create();
	}

	public static ICFCPoint CreateCFCPoint()
	{
		return s_bag.Value.CFCPointProvider.Create();
	}

	public static ICFCRoutingConnection2 CreateCFCRoutingConnection()
	{
		return s_bag.Value.CFCRoutingConnectionProvider.Create();
	}

	public static ICFCMonitoringConnection CreateCFCMonitoringConnection()
	{
		return s_bag.Value.CFCMonitoringConnectionProvider.Create();
	}

	public static ICFCItemComparer CreateCFCItemComparer()
	{
		return s_bag.Value.CFCItemComparerProvider.Create();
	}

	public static IMethodEmbeddedDiffViewer CreateMethodEmbeddedDiffViewer()
	{
		return s_bag.Value.MethodEmbeddedDiffViewerProvider.Create();
	}

	public static IMethodEditor CreateMethodEditor()
	{
		return s_bag.Value.MethodEditorProvider.Create();
	}

	public static ISingleLineIECTextEditor8 CreateSingleLineIECTextEditor()
	{
		return s_bag.Value.SingleLineIECTextEditorProvider.Create();
	}

	public static ITransitionEmbeddedDiffViewer CreateTransitionEmbeddedDiffViewer()
	{
		return s_bag.Value.TransitionEmbeddedDiffViewerProvider.Create();
	}

	public static ITransitionEditor CreateTransitionEditor()
	{
		return s_bag.Value.TransitionEditorProvider.Create();
	}

	public static IDiffEngine3 CreateDiffEngine()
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

	public static IEnumerable<ICFCCustomToolBoxItemProvider> CreateCFCCustomToolBoxItemProviders()
	{
		return s_bag.Value.CFCCustomToolBoxItemProvidersProvider.Create();
	}

	public static ICFCItemList CreateCFCItemList()
	{
		return s_bag.Value.CFCItemListProvider.Create();
	}

	public static IToolTipService CreateToolTipService()
	{
		return s_bag.Value.ToolTipServiceProvider.Create();
	}
}
