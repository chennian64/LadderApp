using System;
using System.Collections;
using System.Drawing;
using System.Linq;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

internal abstract class AbstractPinGroup : IPinGroup, IEnumerable
{
	private LList<AbstractPin> _pins = new LList<AbstractPin>();

	protected long _lIdBox;

	public abstract string Name { get; }

	public long IdBox
	{
		get
		{
			return _lIdBox;
		}
		set
		{
			_lIdBox = value;
		}
	}

	public AbstractPin[] AllPins => _pins.ToArray();

	public InputPin[] InputPins => _pins.OfType<InputPin>().ToArray();

	public OutputPin[] OutputPins => _pins.OfType<OutputPin>().ToArray();

	public virtual int TotalHeight => Math.Max(InputPins.Length, OutputPins.Length);

	public virtual int TotalWidth
	{
		get
		{
			int num = 0;
			int num2 = 0;
			if (InputPins.Any())
			{
				num = InputPins.Max((InputPin pin) => pin.Name.Length);
			}
			if (OutputPins.Any())
			{
				num2 = OutputPins.Max((OutputPin pin) => pin.Name.Length);
			}
			return num + num2;
		}
	}

	public int InputNameCellsWidth
	{
		get
		{
			if (InputPins.Any((InputPin pin) => pin.NameCell != null))
			{
				return (from pin in InputPins
					where pin.NameCell != null
					select pin.NameCell.Width).Concat(new int[1]).Max();
			}
			return 0;
		}
	}

	public int OutputNameCellsWidth
	{
		get
		{
			if (OutputPins.Any((OutputPin pin) => pin.NameCell != null))
			{
				return (from pin in OutputPins
					where pin.NameCell != null
					select pin.NameCell.Width).Concat(new int[1]).Max();
			}
			return 0;
		}
	}

	public int OutputItemsCellsWidth
	{
		get
		{
			if (OutputPins.Any((OutputPin pin) => pin.OutputCell != null))
			{
				return OutputPins.Where((OutputPin pin) => pin.OutputCell != null).Max((OutputPin pin) => pin.OutputCell.Width);
			}
			return 0;
		}
	}

	public virtual Rectangle BoundingBoxNames
	{
		get
		{
			Rectangle seed = (from pin in _pins
				where pin.NameCell != null
				select pin.NameCell.Bounds).FirstOrDefault();
			return (from pin in _pins
				where pin.NameCell != null
				select pin.NameCell.Bounds).Aggregate(seed, Rectangle.Union);
		}
	}

	public AbstractPin this[int i] => _pins[i];

	public abstract GroupState State { get; }

	public abstract Rectangle BoundingBoxOverall { get; }

	public void AddPin(AbstractPin pin)
	{
		_pins.Add(pin);
	}

	public bool HasPin(string stName)
	{
		return _pins.FirstOrDefault((AbstractPin p) => p.Name.Equals(stName, StringComparison.OrdinalIgnoreCase)) != null;
	}

	public bool HasPin(AbstractPin pin)
	{
		return _pins.Contains(pin, new PinComparer());
	}

	public AbstractPin GetPin(string stPinName)
	{
		return _pins.FirstOrDefault((AbstractPin p) => p.Name.Equals(stPinName, StringComparison.OrdinalIgnoreCase));
	}

	public bool RemovePin(AbstractPin pin)
	{
		return _pins.Remove(pin);
	}

	public bool RemovePin(string stPinName)
	{
		AbstractPin pin = GetPin(stPinName);
		if (pin != null)
		{
			return RemovePin(pin);
		}
		return false;
	}

	public void Move(AbstractPin pin, IPinGroup toGroup)
	{
		RemovePin(pin);
		toGroup.RemovePin(pin.Name);
		toGroup.AddPin(pin);
	}

	public IEnumerator GetEnumerator()
	{
		return _pins.GetEnumerator();
	}

	public void Move(AbstractPin pin, IPinGroup toGroup, bool bDeleteInToGroup)
	{
		RemovePin(pin);
		if (bDeleteInToGroup)
		{
			toGroup.RemovePin(pin.Name);
		}
		toGroup.AddPin(pin);
	}
}
