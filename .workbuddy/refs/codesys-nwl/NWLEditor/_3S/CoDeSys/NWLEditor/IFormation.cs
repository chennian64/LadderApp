using System.Drawing;

namespace _3S.CoDeSys.NWLEditor;

public interface IFormation
{
	IFormation[] Elements { get; }

	Rectangle BoundingBox { get; }

	Point Input { get; set; }

	Point Output { get; set; }

	IFormation Auxiliary { get; set; }

	bool CanBeSkipped { get; set; }

	void AddElement(IFormation formation);

	void InsertElement(IFormation formation, int index);

	void RemoveElement(int index);

	void Move(int x, int y);
}
