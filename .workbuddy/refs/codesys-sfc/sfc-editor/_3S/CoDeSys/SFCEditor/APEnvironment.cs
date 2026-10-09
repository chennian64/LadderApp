using System;
using System.Collections.Generic;
using _3S.CoDeSys.ActionEditor;
using _3S.CoDeSys.ActionObject;
using _3S.CoDeSys.AutoDeclare;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Messages;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.Core.Options;
using _3S.CoDeSys.Core.Views;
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

internal static class APEnvironment
{
	private static Lazy<DependencyBag> s_bag = new Lazy<DependencyBag>(() => new DependencyBag());

	public static IOnlineManager OnlineMgr => s_bag.Value.OnlineMgrProvider.Value;

	public static IObjectManager ObjectMgr => s_bag.Value.ObjectMgrProvider.Value;

	public static IMessageStorage2 MessageStorage => s_bag.Value.MessageStorageProvider.Value;

	public static IMessageServiceWithKeys2 MessageService => s_bag.Value.MessageServiceProvider.Value;

	public static IOptionStorage OptionStorage => s_bag.Value.OptionStorageProvider.Value;

	public static IEngine Engine => s_bag.Value.EngineProvider.Value;

	public static ILanguageModelManager9 LanguageModelMgr => s_bag.Value.LanguageModelMgrProvider.Value;

	public static IWinFormWrapper FrameForm => s_bag.Value.FrameFormProxy.FrameForm;

	public static ILanguageModelUtilities2 LanguageModelUtilities => s_bag.Value.LanguageModelUtilitiesProvider.Value;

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

	public static IIntelliSenseBuilder CreateIntelliSenseBuilder()
	{
		return s_bag.Value.IntelliSenseBuilderProvider.Create();
	}

	public static IInputAssistantService CreateInputAssistantService()
	{
		return s_bag.Value.InputAssistantServiceProvider.Create();
	}

	public static IDiffComparer CreateSFCElementsComparer()
	{
		return s_bag.Value.SFCElementsComparerProvider.Create();
	}

	public static IDiffComparer CreateSFCAttributesComparer()
	{
		return s_bag.Value.SFCAttributesComparerProvider.Create();
	}

	public static ISFCElementFactory2 CreateSFCElementFactory()
	{
		return s_bag.Value.SFCElementFactoryProvider.Create();
	}

	public static IImplementationObjectFactory CreateSFCImplementationObjectFactory()
	{
		return s_bag.Value.SFCImplementationObjectFactoryProvider.Create();
	}

	public static IArchiveWriter CreateBinaryArchiveWriter()
	{
		return s_bag.Value.BinaryArchiveWriterProvider.Create();
	}

	public static IArchiveReader CreateBinaryArchiveReader()
	{
		return s_bag.Value.BinaryArchiveReaderProvider.Create();
	}

	public static IAddObjectService CreateAddObjectService()
	{
		return s_bag.Value.AddObjectServiceProvider.Create();
	}

	public static IAutoDeclareService4 CreateAutoDeclareService()
	{
		return s_bag.Value.AutoDeclareServiceProvider.Create();
	}

	public static ISingleLineIECTextEditor CreateSingleLineIECTextEditor()
	{
		return s_bag.Value.SingleLineIECTextEditorProvider.Create();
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

	public static ISFCEmbeddedDiffViewer CreateSFCEmbeddedDiffViewer()
	{
		return s_bag.Value.SFCEmbeddedDiffViewerProvider.Create();
	}

	public static IPropertyViewNodeItemFactory CreatePropertyViewNodeItemFactory()
	{
		return s_bag.Value.PropertyViewNodeItemFactoryProvider.Create();
	}

	public static IActionObject2 CreateActionObject()
	{
		return s_bag.Value.ActionObjectProvider.Create();
	}

	public static IActionObjectDuplicationModeProperty CreateEmbeddedActionProperty()
	{
		return s_bag.Value.EmbeddedActionPropertyProvider.Create();
	}

	public static ITransitionObjectDuplicationModeProperty CreateEmbeddedTransitionProperty()
	{
		return s_bag.Value.EmbeddedTransitionPropertyProvider.Create();
	}

	public static IEnumerable<IImplementationObjectFactory> CreateImplementationObjectFactories()
	{
		return s_bag.Value.ImplementationObjectFactoriesProvider.Create();
	}

	public static ICommonHelper CreateCommonHelper()
	{
		return s_bag.Value.CommonHelperProvider.Create();
	}

	public static IEmbeddedObjectsReferenceCollector CreateSFCEmbeddedObjectsReferenceCollector()
	{
		return s_bag.Value.SFCEmbeddedObjectsReferenceCollectorProvider.Create();
	}
}
