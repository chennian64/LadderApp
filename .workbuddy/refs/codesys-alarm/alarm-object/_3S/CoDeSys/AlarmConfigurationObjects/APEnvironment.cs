using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Messages;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.Core.Options;
using _3S.CoDeSys.Core.TargetSettings;
using _3S.CoDeSys.LanguageModelUtilities;
using _3S.CoDeSys.LibManObject;
using _3S.CoDeSys.ObjectManagerUtilities;
using _3S.CoDeSys.Refactoring;
using _3S.CoDeSys.TaskConfigUtilities;
using _3S.CoDeSys.TextList;
using _3S.CoDeSys.VisualElem;
using _3S.CoDeSys.VisualObject;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

internal static class APEnvironment
{
	private static Lazy<DependencyBag> s_bag = new Lazy<DependencyBag>(() => new DependencyBag());

	public static IMessageServiceWithKeys MessageService => s_bag.Value.MessageServiceProvider.Value;

	public static IOnlineManager9 OnlineMgr => s_bag.Value.OnlineMgrProvider.Value;

	public static ITargetSettingsManager TargetSettingsMgr => s_bag.Value.TargetSettingsMgrProvider.Value;

	public static ITargetSettingsProvider TargetSettingsProvider => s_bag.Value.TargetSettingsProviderProvider.Value;

	public static IProjectStructureEventListenerManager EventListener => s_bag.Value.EventListenerProvider.Value;

	public static IObjectManagerUtilities3 ObjectMgrUtilities => s_bag.Value.ObjectMgrUtilitiesProvider.Value;

	public static IObjectManager14 ObjectMgr => s_bag.Value.ObjectMgrProvider.Value;

	public static ILibraryLoader6 LibraryLoader => s_bag.Value.LibraryLoaderProvider.Value;

	public static IMessageStorage MessageStorage => s_bag.Value.MessageStorageProvider.Value;

	public static ITokenBasedReplacer TokenBasedReplacer => s_bag.Value.TokenBasedReplacerProvider.Value;

	public static IAlarmColumnLookup AlarmTableColumns => s_bag.Value.AlarmTableColumnsProvider.Value;

	public static IAlarmNotificationActionColumnLookup AlarmNotificationTableColumns => s_bag.Value.AlarmNotificationTableColumnsProvider.Value;

	public static IDisplayOptionsColumnLookup DisplayOptionsTableColumns => s_bag.Value.DisplayOptionsTableColumnsProvider.Value;

	public static IAdditionalParameterStructureColumnLookup AdditionalParameterStructureTableColumns => s_bag.Value.AdditionalParameterStructureTableColumnsProvider.Value;

	public static ITextListObjectChangeNotifier TextListObjectChangeNotifier => s_bag.Value.TextListObjectChangeNotifierProvider.Value;

	public static IEngine Engine => s_bag.Value.EngineProvider.Value;

	public static ILanguageModelManager6 LanguageModelMgr => s_bag.Value.LanguageModelMgrProvider.Value;

	public static ICompilerVersionManager6 CompilerVersionMgr => s_bag.Value.CompilerVersionMgrProvider.Value;

	public static IRefactoringService RefactoringService => s_bag.Value.RefactoringServiceProvider.Value;

	public static IOptionStorage OptionStorage => s_bag.Value.OptionStorageProvider.Value;

	public static IDatabaseFileAlarmStorageObject CreateDatabaseFileAlarmStorageObject()
	{
		return s_bag.Value.DatabaseFileAlarmStorageObjectProvider.Create();
	}

	public static IAlarmClassObject CreateAlarmClassObject()
	{
		return s_bag.Value.AlarmClassObjectProvider.Create();
	}

	public static ITaskConfigUtilities CreateTaskConfigUtilities()
	{
		return s_bag.Value.TaskConfigUtilitiesProvider.Create();
	}

	public static IAlarmTableComplexElementDelegate CreateAlarmTableComplexElementDelegate()
	{
		return s_bag.Value.AlarmTableComplexElementDelegateProvider.Create();
	}

	public static ITextListObject CreateTextListObject()
	{
		return s_bag.Value.TextListObjectProvider.Create();
	}

	public static IExpressionFinder CreateExpressionFinder()
	{
		return s_bag.Value.ExpressionFinderProvider.Create();
	}

	public static IVisualObjectSearchAlgorithms3 CreateCachingVisualizationAlgorithmHelper()
	{
		return s_bag.Value.CachingVisualizationAlgorithmHelperProvider.Create();
	}
}
