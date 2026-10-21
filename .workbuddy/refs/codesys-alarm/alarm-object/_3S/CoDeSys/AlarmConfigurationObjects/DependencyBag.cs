using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.ComponentModel;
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

internal class DependencyBag : IDependencyInjectable
{
	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IOnlineManager9> OnlineMgrProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<ITargetSettingsManager> TargetSettingsMgrProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<ITargetSettingsProvider> TargetSettingsProviderProvider { get; private set; }

	[InjectSpecificInstance("{5bd56248-46fc-4108-be33-ed01ad87d070}")]
	public ISingleInstanceProvider<IDatabaseFileAlarmStorageObject> DatabaseFileAlarmStorageObjectProvider { get; private set; }

	[InjectSpecificInstance("{b8b46f61-c7c1-4259-87e4-26fe674798f9}")]
	public ISingleInstanceProvider<IAlarmClassObject> AlarmClassObjectProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IProjectStructureEventListenerManager> EventListenerProvider { get; private set; }

	[InjectSpecificInstance("{41892ae0-6612-4007-9931-dd544013765f}", Shared = true)]
	public ISharedSingleInstanceProvider<IObjectManagerUtilities3> ObjectMgrUtilitiesProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IObjectManager14> ObjectMgrProvider { get; private set; }

	[InjectSpecificInstance("{2e14c805-0529-4776-a96f-ec7446113cb4}")]
	public ISingleInstanceProvider<ITaskConfigUtilities> TaskConfigUtilitiesProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<ILibraryLoader6> LibraryLoaderProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IMessageStorage> MessageStorageProvider { get; private set; }

	[InjectSpecificInstance("{5ad43649-7a58-4136-9d10-e30374e5b9c5}", Shared = true)]
	public ISharedSingleInstanceProvider<ITokenBasedReplacer> TokenBasedReplacerProvider { get; private set; }

	[InjectSpecificInstance("{fdce1223-b984-4551-ad46-105d30116832}", Shared = true)]
	public ISharedSingleInstanceProvider<IAlarmColumnLookup> AlarmTableColumnsProvider { get; private set; }

	[InjectSpecificInstance("{e7be8f18-120d-4370-a6ea-f8d10e8aa4a3}", Shared = true)]
	public ISharedSingleInstanceProvider<IAlarmNotificationActionColumnLookup> AlarmNotificationTableColumnsProvider { get; private set; }

	[InjectSpecificInstance("{78fedbf2-b42f-4351-bb23-fa13e6fdb3a5}", Shared = true)]
	public ISharedSingleInstanceProvider<IDisplayOptionsColumnLookup> DisplayOptionsTableColumnsProvider { get; private set; }

	[InjectSpecificInstance("{9e4e9614-3019-4322-9c49-b4678825303b}", Shared = true)]
	public ISharedSingleInstanceProvider<IAdditionalParameterStructureColumnLookup> AdditionalParameterStructureTableColumnsProvider { get; private set; }

	[InjectSpecificInstance("{7bcd4c55-fdb9-4143-8dc7-7e77ff1f8352}")]
	public ISingleInstanceProvider<IAlarmTableComplexElementDelegate> AlarmTableComplexElementDelegateProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<ITextListObjectChangeNotifier> TextListObjectChangeNotifierProvider { get; private set; }

	[InjectSpecificInstance("{2bef0454-1bd3-412a-ac2c-af0f31dbc40f}")]
	public ISingleInstanceProvider<ITextListObject> TextListObjectProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IEngine> EngineProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<ILanguageModelManager6> LanguageModelMgrProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<ICompilerVersionManager6> CompilerVersionMgrProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IMessageServiceWithKeys> MessageServiceProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IRefactoringService> RefactoringServiceProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IOptionStorage> OptionStorageProvider { get; private set; }

	[InjectSpecificInstance("{B6C02CF5-B1A8-4F25-AA33-5EFB7246F7FA}")]
	public ISingleInstanceProvider<IExpressionFinder> ExpressionFinderProvider { get; private set; }

	[InjectSpecificInstance("{bdf35711-9d78-4929-a9b3-fbea729d6915}")]
	public ISingleInstanceProvider<IVisualObjectSearchAlgorithms3> CachingVisualizationAlgorithmHelperProvider { get; private set; }

	public DependencyBag()
	{
		ComponentModel.Singleton.InjectDependencies((IDependencyInjectable)(object)this, GetType());
	}

	public void InjectionComplete()
	{
	}
}
