using System.Collections;
using System.Drawing;

namespace _3S.CoDeSys.NWLEditor;

internal interface IPinGroup : IEnumerable
{
	long IdBox { get; set; }

	AbstractPin this[int i] { get; }

	AbstractPin[] AllPins { get; }

	InputPin[] InputPins { get; }

	OutputPin[] OutputPins { get; }

	int TotalHeight { get; }

	int TotalWidth { get; }

	GroupState State { get; }

	Rectangle BoundingBoxNames { get; }

	Rectangle BoundingBoxOverall { get; }

	string Name { get; }

	void AddPin(AbstractPin pin);

	bool HasPin(string stName);

	bool HasPin(AbstractPin pin);

	AbstractPin GetPin(string stPinName);

	bool RemovePin(AbstractPin pin);

	bool RemovePin(string stPinName);

	void Move(AbstractPin pin, IPinGroup toGroup);

	void Move(AbstractPin pin, IPinGroup toGroup, bool bDeleteInToGroup);
}
