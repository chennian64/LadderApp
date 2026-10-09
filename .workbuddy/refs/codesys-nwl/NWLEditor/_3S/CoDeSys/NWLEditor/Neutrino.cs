using System.Drawing;

namespace _3S.CoDeSys.NWLEditor;

internal class Neutrino : AbstractFormation
{
	public override IFormation[] Elements => null;

	public override Rectangle BoundingBox => Rectangle.Empty;

	public override void AddElement(IFormation formation)
	{
	}

	public override void InsertElement(IFormation formation, int index)
	{
	}

	public override void RemoveElement(int index)
	{
	}

	public override void InvalidateBounds()
	{
	}

	public override void Move(int x, int y)
	{
	}
}
