namespace _3S.CoDeSys.NWLEditor;

public interface IAdapterCommands
{
	void ExecuteCommandNegate(params string[] args);

	void ExecuteCommandSetReset(params string[] args);

	void ExecuteCommandTrigger(params string[] args);

	void ExecuteCommandInsertContact(params string[] args);

	void ExecuteCommandInsertContactParallel(params string[] args);

	void ExecuteCommandInsertILLine(params string[] args);
}
