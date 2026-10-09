using System.Drawing;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

internal abstract class AbstractFormation : IFormation, IHasOnlineValue
{
	private Point _pInput;

	protected Point _pOutput;

	protected LList<IFormation> _listElements = new LList<IFormation>();

	protected Rectangle _rBoundingBox = Rectangle.Empty;

	private INWLOnlineValue _online;

	public virtual IFormation[] Elements => _listElements.ToArray();

	public Point Input
	{
		get
		{
			return _pInput;
		}
		set
		{
			_pInput = value;
		}
	}

	public Point Output
	{
		get
		{
			return _pOutput;
		}
		set
		{
			_pOutput = value;
		}
	}

	public virtual Rectangle BoundingBox
	{
		get
		{
			if (_rBoundingBox.IsEmpty)
			{
				bool flag = true;
				foreach (IFormation listElement in _listElements)
				{
					Rectangle boundingBox = listElement.BoundingBox;
					if (!boundingBox.IsEmpty)
					{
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
			}
			return _rBoundingBox;
		}
	}

	public virtual IFormation Auxiliary
	{
		get
		{
			return null;
		}
		set
		{
		}
	}

	public Point InputAbsolute => Point.Add(_rBoundingBox.Location, new Size(_pInput));

	public Point OutputAbsolute => Point.Add(_rBoundingBox.Location, new Size(_pOutput));

	public INWLOnlineValue Online
	{
		get
		{
			return _online;
		}
		set
		{
			_online = value;
		}
	}

	public bool CanBeSkipped { get; set; }

	public virtual void AddElement(IFormation formation)
	{
		_listElements.Add(formation);
	}

	public virtual void InsertElement(IFormation formation, int index)
	{
		_listElements.Insert(index, formation);
	}

	public virtual void RemoveElement(int index)
	{
		_listElements.RemoveAt(index);
	}

	public virtual void Move(int x, int y)
	{
		foreach (IFormation listElement in _listElements)
		{
			listElement?.Move(x, y);
		}
		_rBoundingBox.Offset(x, y);
	}

	public void MoveWithoutSkipped(int x, int y)
	{
		foreach (IFormation listElement in _listElements)
		{
			if (listElement != null && !listElement.CanBeSkipped)
			{
				listElement.Move(x, y);
			}
		}
		_rBoundingBox.Offset(x, y);
	}

	public virtual void InvalidateBounds()
	{
		_rBoundingBox = Rectangle.Empty;
		foreach (IFormation listElement in _listElements)
		{
			if (listElement is AbstractFormation)
			{
				(listElement as AbstractFormation).InvalidateBounds();
			}
		}
	}
}
