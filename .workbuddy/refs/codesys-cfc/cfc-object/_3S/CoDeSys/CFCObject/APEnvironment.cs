using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.LanguageModelUtilities;
using _3S.CoDeSys.ProjectLocalization;
using _3S.CoDeSys.Refactoring;

namespace _3S.CoDeSys.CFCObject;

internal static class APEnvironment
{
	private static Lazy<DependencyBag> s_bag = new Lazy<DependencyBag>(() => new DependencyBag());

	public static IRefactoringService RefactoringService => s_bag.Value.RefactoringServiceProvider.Value;

	public static IEngine3 Engine => s_bag.Value.EngineProvider.Value;

	public static ICompilerVersionManager6 CompilerVersionMgr => s_bag.Value.CompilerVersionMgrProvider.Value;

	public static IObjectManager6 ObjectMgr => s_bag.Value.ObjectMgrProvider.Value;

	public static ILanguageModelManager17 LanguageModelMgr => s_bag.Value.LanguageModelMgrProvider.Value;

	public static ICrossReferenceService2 CrossReferenceService => s_bag.Value.CrossReferenceServiceProvider.Value;

	public static ILanguageModelUtilities LanguageModelUtilities => s_bag.Value.LanguageModelUtilitiesProvider.Value;

	public static ILocalizationManager LocalizationManagerOrNull => s_bag.Value.LocalizationManagerProvider.Value;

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

	public static IConversionOperatorsInputAssistantCategory CreateConversionOperatorsInputAssistantCategory()
	{
		return s_bag.Value.ConversionOperatorsInputAssistantCategoryProvider.Create();
	}

	public static ILabelsInputAssistantCategory CreateLabelsInputAssistantCategory()
	{
		return s_bag.Value.LabelsInputAssistantCategoryProvider.Create();
	}

	public static IArchiveWriter CreateBinaryArchiveWriter()
	{
		return s_bag.Value.BinaryArchiveWriterProvider.Create();
	}
}
