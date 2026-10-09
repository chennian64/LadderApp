using System;
using System.Collections.Generic;
using _3S.CoDeSys.CommonUtility.GenericValue;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Options;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.LibManObject;
using _3S.CoDeSys.ProjectInfoObject;
using _3S.CoDeSys.ProjectLocalization;
using _3S.CoDeSys.Refactoring;
using _3S.CoDeSys.WorkspaceObject;

namespace _3S.CoDeSys.SFCObject;

internal static class APEnvironment
{
	private static Lazy<DependencyBag> s_bag = new Lazy<DependencyBag>(() => new DependencyBag());

	public static IMessageServiceWithKeys MessageService => s_bag.Value.MessageServiceProvider.Value;

	public static IRefactoringService RefactoringService => s_bag.Value.RefactoringServiceProvider.Value;

	public static IObjectManager ObjectMgr => s_bag.Value.ObjectMgrProvider.Value;

	public static ILibraryLoader6 LibraryLoader => s_bag.Value.LibraryLoaderProvider.Value;

	public static IOptionStorage OptionStorage => s_bag.Value.OptionStorageProvider.Value;

	public static IEngine3 Engine => s_bag.Value.EngineProvider.Value;

	public static ILanguageModelManager22 LanguageModelMgr => s_bag.Value.LanguageModelMgrProvider.Value;

	public static ICompilerVersionManager6 CompilerVersionMgr => s_bag.Value.CompilerVersionMgrProvider.Value;

	public static IEnumerable<ISFCAttributeFactory> SFCAttributeFactories => s_bag.Value.SFCAttributeFactoriesProvider.Value;

	public static ILocalizationManager LocalizationManagerOrNull => s_bag.Value.LocalizationManagerProvider.Value;

	public static IVersion CreateVersionImpl()
	{
		return s_bag.Value.VersionImplProvider.Create();
	}

	public static IVariablesInputAssistantCategory CreateVariablesInputAssistantCategory()
	{
		return s_bag.Value.VariablesInputAssistantCategoryProvider.Create();
	}

	public static IGenericValueFactory CreateGenericValueFactory()
	{
		return s_bag.Value.GenericValueFactoryProvider.Create();
	}

	public static IWorkspaceObject CreateWorkspaceObject()
	{
		return s_bag.Value.WorkspaceObjectProvider.Create();
	}

	public static ISFCLocalizer TryCreateLocalizer(Guid typeGuid)
	{
		return s_bag.Value.AnyLocalizerProvider.TryCreate(typeGuid);
	}
}
