using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.ComponentModel;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.LanguageModelUtilities;
using _3S.CoDeSys.ProjectLocalization;
using _3S.CoDeSys.Refactoring;

namespace _3S.CoDeSys.CFCObject;

internal class DependencyBag : IDependencyInjectable
{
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

	[InjectSpecificInstance("{8b56a3e9-657d-4547-831f-fd3f143d9031}")]
	public ISingleInstanceProvider<IConversionOperatorsInputAssistantCategory> ConversionOperatorsInputAssistantCategoryProvider { get; private set; }

	[InjectSpecificInstance("{491054f1-852b-4fbe-b724-c1f05ae81b9e}")]
	public ISingleInstanceProvider<ILabelsInputAssistantCategory> LabelsInputAssistantCategoryProvider { get; private set; }

	[InjectSpecificInstance("{09f6e846-4a4c-42b7-a18a-fc6b591081d8}")]
	public ISingleInstanceProvider<IArchiveWriter> BinaryArchiveWriterProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IRefactoringService> RefactoringServiceProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IEngine3> EngineProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<ICompilerVersionManager6> CompilerVersionMgrProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IObjectManager6> ObjectMgrProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<ILanguageModelManager17> LanguageModelMgrProvider { get; private set; }

	[InjectSpecificInstance("{46b78f02-d871-41df-a993-382aff8fc20c}", Shared = true)]
	public ISharedSingleInstanceProvider<ICrossReferenceService2> CrossReferenceServiceProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<ILanguageModelUtilities> LanguageModelUtilitiesProvider { get; private set; }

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
