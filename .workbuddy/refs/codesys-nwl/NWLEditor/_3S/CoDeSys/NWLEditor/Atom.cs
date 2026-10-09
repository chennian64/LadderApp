#define DEBUG
using System.Diagnostics;

namespace _3S.CoDeSys.NWLEditor;

internal class Atom : AbstractFormation
{
	public override void AddElement(IFormation formation)
	{
		Debug.Assert(formation is Particle || formation is Atom, "Innapropriate formation type");
		_listElements.Add(formation);
	}

	public override void InsertElement(IFormation formation, int index)
	{
		Debug.Assert(formation is Particle || formation is Atom, "Innapropriate formation type");
		_listElements.Insert(index, formation);
	}
}
