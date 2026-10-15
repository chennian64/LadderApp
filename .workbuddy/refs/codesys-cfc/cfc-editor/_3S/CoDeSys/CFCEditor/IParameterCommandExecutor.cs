namespace _3S.CoDeSys.CFCEditor;

public interface IParameterCommandExecutor : ICommandExecutor
{
	ICFCParameterPresenter Presenter { get; }
}
