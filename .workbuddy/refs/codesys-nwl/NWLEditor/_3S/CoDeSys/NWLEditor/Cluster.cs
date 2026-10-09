using System.Drawing;

namespace _3S.CoDeSys.NWLEditor;

internal class Cluster : Formation
{
	private IFormation _main;

	private Point[] _pInputs;

	private Rectangle _rInputs;

	private IFormation _formationStrings;

	private int _xSpaceRight;

	private int _xSpaceLeft;

	public int SpaceRight
	{
		get
		{
			return _xSpaceRight;
		}
		set
		{
			_xSpaceRight = value;
		}
	}

	public int SpaceLeft
	{
		get
		{
			return _xSpaceLeft;
		}
		set
		{
			_xSpaceLeft = value;
		}
	}

	public IFormation Main
	{
		get
		{
			return _main;
		}
		set
		{
			_main = value;
		}
	}

	public Point[] Inputs
	{
		get
		{
			return _pInputs;
		}
		set
		{
			_pInputs = value;
		}
	}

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

	public override Rectangle BoundingBox
	{
		get
		{
			if (_listElements.Count > 0)
			{
				_rBoundingBox = InputsBoundingBox;
				_rBoundingBox = Rectangle.Union(_rBoundingBox, _main.BoundingBox);
			}
			else
			{
				_rBoundingBox = _main.BoundingBox;
			}
			_rBoundingBox.Width += _xSpaceRight;
			return _rBoundingBox;
		}
	}

	public Rectangle InputsBoundingBox
	{
		get
		{
			if (_rInputs.IsEmpty)
			{
				_rInputs = base.BoundingBox;
			}
			return _rInputs;
		}
	}

	public Rectangle ParentsBoundingBox
	{
		get
		{
			Rectangle rectangle = Rectangle.Empty;
			bool flag = true;
			foreach (IFormation listElement in _listElements)
			{
				_listElements.IndexOf(listElement);
				if (!listElement.BoundingBox.IsEmpty && listElement is Cluster)
				{
					Rectangle boundingBox = ((Cluster)listElement).Main.BoundingBox;
					if (flag)
					{
						rectangle = boundingBox;
						flag = false;
					}
					else
					{
						rectangle = Rectangle.Union(rectangle, boundingBox);
					}
				}
			}
			return rectangle;
		}
	}

	public override void InvalidateBounds()
	{
		base.InvalidateBounds();
		_rInputs = Rectangle.Empty;
		(_main as AbstractFormation).InvalidateBounds();
		_pOutput = Point.Add(Point.Subtract(_main.BoundingBox.Location, new Size(BoundingBox.Location)), new Size(_main.Output));
	}

	public override void Move(int x, int y)
	{
		MoveWithoutSkipped(x, y);
		_rInputs.Offset(x, y);
		(_main as AbstractFormation).Move(x, y);
		if (_formationStrings != null)
		{
			_formationStrings.Move(x, y);
		}
	}
}
