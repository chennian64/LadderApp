#define DEBUG
using System.Diagnostics;
using System.Drawing;

namespace _3S.CoDeSys.NWLEditor;

internal class FormationOR : Formation
{
	private IFormation _formationAux;

	private IFormation _formationStrings;

	public IFormation Strings
	{
		get
		{
			return _formationStrings;
		}
		set
		{
			_formationStrings = value;
		}
	}

	public override IFormation Auxiliary
	{
		get
		{
			return _formationAux;
		}
		set
		{
			_formationAux = value;
		}
	}

	public override Rectangle BoundingBox
	{
		get
		{
			if (_rBoundingBox.IsEmpty)
			{
				Debug.Assert(_listElements.Count == _formationStrings.Elements.Length);
				bool flag = true;
				for (int i = 0; i < _listElements.Count; i++)
				{
					IFormation formation = Elements[i];
					Rectangle boundingBox = formation.BoundingBox;
					if (_formationStrings.Elements[i] is Particle particle)
					{
						Debug.Assert(particle.Cell is NWLConnectionCell);
						int width = (particle.Cell as NWLConnectionCell).Width;
						boundingBox.Width = formation.Output.X + width;
					}
					if (flag)
					{
						_rBoundingBox = boundingBox;
						flag = false;
					}
					else
					{
						_rBoundingBox = Rectangle.Union(_rBoundingBox, boundingBox);
					}
				}
			}
			return _rBoundingBox;
		}
	}

	public override void Move(int x, int y)
	{
		base.Move(x, y);
		if (_formationAux != null)
		{
			_formationAux.Move(x, y);
		}
		if (_formationStrings != null)
		{
			_formationStrings.Move(x, y);
		}
	}
}
