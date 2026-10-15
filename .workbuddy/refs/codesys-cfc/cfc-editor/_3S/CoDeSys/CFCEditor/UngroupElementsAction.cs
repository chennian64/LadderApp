namespace _3S.CoDeSys.CFCEditor;

internal class UngroupElementsAction : AbstractElementGroupAction
{
	public override string Description => string.Empty;

	public UngroupElementsAction(IHost host)
		: base(host, null)
	{
	}

	public override object Redo()
	{
		Ungroup();
		return null;
	}

	public override object Undo()
	{
		Group();
		return null;
	}
}
