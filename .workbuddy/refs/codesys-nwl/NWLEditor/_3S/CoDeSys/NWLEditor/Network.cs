using System.Drawing;

namespace _3S.CoDeSys.NWLEditor;

internal class Network : AbstractFormation
{
	private IFormation _formationDestination;

	private IFormation _formationSource;

	private Rectangle _rSource;

	public IFormation Destination
	{
		get
		{
			return _formationDestination;
		}
		set
		{
			_formationDestination = value;
		}
	}

	public IFormation Source
	{
		get
		{
			return _formationSource;
		}
		set
		{
			_formationSource = value;
		}
	}

	public override Rectangle BoundingBox
	{
		get
		{
			_rBoundingBox = SourceBoundingBox;
			_rBoundingBox = Rectangle.Union(_rBoundingBox, _formationDestination.BoundingBox);
			return _rBoundingBox;
		}
	}

	public Rectangle SourceBoundingBox
	{
		get
		{
			if (_rSource.IsEmpty)
			{
				_rSource = _formationSource.BoundingBox;
			}
			return _rSource;
		}
	}

	public override void InvalidateBounds()
	{
		base.InvalidateBounds();
		_rSource = Rectangle.Empty;
		(_formationSource as AbstractFormation).InvalidateBounds();
		(_formationDestination as AbstractFormation).InvalidateBounds();
	}
}
