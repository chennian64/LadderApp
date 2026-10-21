using System;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Messages;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.Core.Options;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.IECTextEditor;
using _3S.CoDeSys.ImagePool;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.ObjectManagerUtilities;
using _3S.CoDeSys.ProjectCompare;
using _3S.CoDeSys.RuntimeStorage;
using _3S.CoDeSys.TextList;

namespace _3S.CoDeSys.AlarmConfigurationEditors;

internal static class APEnvironment
{
	private static Lazy<DependencyBag> s_bag = new Lazy<DependencyBag>(() => new DependencyBag());

	public static IWinFormWrapper FrameForm => s_bag.Value.FrameFormProxy.FrameForm;

	public static IMessageServiceWithKeys MessageService => s_bag.Value.MessageServiceProvider.Value;

	public static IOnlineManager OnlineMgr => s_bag.Value.OnlineMgrProvider.Value;

	public static IEditorPositionCalculator2 EditorPositionCalculator => s_bag.Value.EditorPositionCalculatorProvider.Value;

	public static IAlarmNotificationActionFactory AlarmNotificationActionFactory => s_bag.Value.AlarmNotificationActionFactoryProvider.Value;

	public static IAlarmStateGraphFactory AlarmStateGraphFactory => s_bag.Value.AlarmStateGraphFactoryProvider.Value;

	public static ICallNotifiable CallNotifiable => s_bag.Value.CallNotifiableProvider.Value;

	public static IObjectManagerUtilities3 ObjectMgrUtilities => s_bag.Value.ObjectMgrUtilitiesProvider.Value;

	public static IObjectManager8 ObjectMgr => s_bag.Value.ObjectMgrProvider.Value;

	public static IMessageStorage MessageStorage => s_bag.Value.MessageStorageProvider.Value;

	public static IOptionStorage OptionStorage => s_bag.Value.OptionStorageProvider.Value;

	public static ITextListObjectChangeNotifier TextListObjectChangeNotifier => s_bag.Value.TextListObjectChangeNotifierProvider.Value;

	public static IEngine Engine => s_bag.Value.EngineProvider.Value;

	public static ILanguageModelManager9 LanguageModelMgr => s_bag.Value.LanguageModelMgrProvider.Value;

	public static IUndoManager CreateUndoMgr()
	{
		return s_bag.Value.UndoMgrProvider.Create();
	}

	public static IStorageSizeLimit CreateStorageSizeLimit()
	{
		return s_bag.Value.StorageSizeLimitProvider.Create();
	}

	public static ICountRecordsLimit CreateCountRecordsLimit()
	{
		return s_bag.Value.CountRecordsLimitProvider.Create();
	}

	public static IFileLimit CreateNoLimit()
	{
		return s_bag.Value.NoLimitProvider.Create();
	}

	public static IImagePoolSearcher CreateImagePoolSearcher()
	{
		return s_bag.Value.ImagePoolSearcherProvider.Create();
	}

	public static ITreeTableViewEditor CreateImagePoolItemTreeTableViewEditor()
	{
		return s_bag.Value.ImagePoolItemTreeTableViewEditorProvider.Create();
	}

	public static ITreeTableViewRenderer CreateImagePoolItemTreeTableViewRenderer()
	{
		return s_bag.Value.ImagePoolItemTreeTableViewRendererProvider.Create();
	}

	public static INullableColor CreateNullableColor()
	{
		return s_bag.Value.NullableColorProvider.Create();
	}

	public static IAlarm CreateAlarm()
	{
		return s_bag.Value.AlarmProvider.Create();
	}

	public static IAlarmNotifiableFactory CreateAlarmNotifiableFactory()
	{
		return s_bag.Value.AlarmNotifiableFactoryProvider.Create();
	}

	public static IDisplayOptions CreateDisplayOptions()
	{
		return s_bag.Value.DisplayOptionsProvider.Create();
	}

	public static IObservationTypeFactory CreateObservationTypeFactory()
	{
		return s_bag.Value.ObservationTypeFactoryProvider.Create();
	}

	public static IPOUsInputAssistantCategory CreatePOUsInputAssistantCategory()
	{
		return s_bag.Value.POUsInputAssistantCategoryProvider.Create();
	}

	public static IVariablesInputAssistantCategory CreateVariablesInputAssistantCategory()
	{
		return s_bag.Value.VariablesInputAssistantCategoryProvider.Create();
	}

	public static ISTImplementationKeywordsInputAssistantCategory CreateSTImplementationKeywordsInputAssistantCategory()
	{
		return s_bag.Value.STImplementationKeywordsInputAssistantCategoryProvider.Create();
	}

	public static IConversionOperatorsInputAssistantCategory CreateConversionOperatorsInputAssistantCategory()
	{
		return s_bag.Value.ConversionOperatorsInputAssistantCategoryProvider.Create();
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

	public static ISingleLineIECTextEditor CreateSingleLineIECTextEditor()
	{
		return s_bag.Value.SingleLineIECTextEditorProvider.Create();
	}

	public static ITextListRow CreateTextListRow()
	{
		return s_bag.Value.TextListRowProvider.Create();
	}

	public static IDiffGenericViewer CreateGenericDiffView()
	{
		return s_bag.Value.GenericDiffViewProvider.Create();
	}

	public static IDiffGenericModificationsTable CreateDiffModificationsTable()
	{
		return s_bag.Value.DiffModificationsTableProvider.Create();
	}

	public static ITextListObject CreateTextListObject()
	{
		return s_bag.Value.TextListObjectProvider.Create();
	}
}
