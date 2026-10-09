using _3S.CoDeSys.CommonUtility.GenericValue;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.ComponentModel;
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

internal class DependencyBag : IDependencyInjectable
{
	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IMessageServiceWithKeys> MessageServiceProvider { get; private set; }

	[InjectSpecificInstance("{78562ae7-5a2e-4542-9033-c5c093009235}")]
	public ISingleInstanceProvider<IVersion> VersionImplProvider { get; private set; }

	[InjectSpecificInstance("{f769cd81-01ce-4a23-b68f-9da743f87fd5}")]
	public ISingleInstanceProvider<IVariablesInputAssistantCategory> VariablesInputAssistantCategoryProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IObjectManager> ObjectMgrProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<ILibraryLoader6> LibraryLoaderProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IOptionStorage> OptionStorageProvider { get; private set; }

	[InjectSpecificInstance("{b9e19460-423e-4fc7-a67b-0463b777a9a6}")]
	public ISingleInstanceProvider<IGenericValueFactory> GenericValueFactoryProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IEngine3> EngineProvider { get; private set; }

	[InjectSpecificInstance("{8753fe6f-4a22-4320-8103-e553c4fc8e04}")]
	public ISingleInstanceProvider<IWorkspaceObject> WorkspaceObjectProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<ILanguageModelManager22> LanguageModelMgrProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<ICompilerVersionManager6> CompilerVersionMgrProvider { get; private set; }

	[InjectAnyInstance]
	public IAnyInstanceProvider<ISFCLocalizer> AnyLocalizerProvider { get; private set; }

	[InjectMultipleInstances(Shared = true, Optional = true)]
	public ISharedMultipleInstancesProvider<ISFCAttributeFactory> SFCAttributeFactoriesProvider { get; private set; }

	[InjectSingleInstance(Shared = true)]
	public ISharedSingleInstanceProvider<IRefactoringService> RefactoringServiceProvider { get; private set; }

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
