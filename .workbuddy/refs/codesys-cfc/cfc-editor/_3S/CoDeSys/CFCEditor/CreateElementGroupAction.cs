namespace _3S.CoDeSys.CFCEditor;

internal class CreateElementGroupAction : AbstractElementGroupAction
{
	public override string Description => string.Empty;

	public CreateElementGroupAction(IHost host, long[] selectedItems)
		: base(host, selectedItems)
	{
	}

	public override object Redo()
	{
		return Group();
	}

	public override object Undo()
	{
		Ungroup();
		return new long[0];
	}
}
