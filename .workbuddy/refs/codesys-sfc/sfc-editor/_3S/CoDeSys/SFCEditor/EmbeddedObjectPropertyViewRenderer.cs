using System;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.PropertyView;

namespace _3S.CoDeSys.SFCEditor;

[TypeGuid("{2C301AAC-6D85-4F40-84E4-F7EDC255B63D}")]
public class EmbeddedObjectPropertyViewRenderer : IPropertyViewRenderer
{
	public static Guid Guid => ((TypeGuidAttribute)typeof(EmbeddedObjectPropertyViewRenderer).GetCustomAttributes(typeof(TypeGuidAttribute), inherit: false)[0]).Guid;

	internal EmbeddedObjectPropertyViewRenderer()
	{
	}

	public void DrawCell(IPropertyViewNodeDescription nodeDescription, int nColumnIndex, Graphics g)
	{
		if (nodeDescription == null)
		{
			throw new ArgumentNullException("node");
		}
		if (g == null)
		{
			throw new ArgumentNullException("g");
		}
		if (nodeDescription.Value == null)
		{
			return;
		}
		string stringRepresentation = GetStringRepresentation(nodeDescription, nColumnIndex);
		if (stringRepresentation == null)
		{
			return;
		}
		stringRepresentation = stringRepresentation.Replace("\r\n", "  ");
		stringRepresentation = stringRepresentation.Replace("\r", "  ");
		stringRepresentation = stringRepresentation.Replace("\n", "  ");
		Rectangle bounds = nodeDescription.Bounds;
		bounds.X += 2;
		bounds.Width -= 2;
		using (Brush brush = new SolidBrush(Color.Transparent))
		{
			g.FillRectangle(brush, bounds);
		}
		using Brush brush2 = new SolidBrush(Color.Gray);
		using Font font = new Font(nodeDescription.Font, FontStyle.Italic);
		TextFormatFlags flags = TextFormatFlags.EndEllipsis | TextFormatFlags.NoPrefix | TextFormatFlags.SingleLine | TextFormatFlags.VerticalCenter;
		TextRenderer.DrawText(g, stringRepresentation, font, bounds, ((SolidBrush)brush2).Color, Color.Transparent, flags);
	}

	public Rectangle GetEditableArea(IPropertyViewNodeDescription nodeDescription, int nColumnIndex, Graphics g)
	{
		return nodeDescription.Bounds;
	}

	public int GetPreferredWidth(IPropertyViewNodeDescription nodeDescription, int nColumnIndex, Graphics g)
	{
		return nodeDescription.Bounds.Width;
	}

	public string GetStringRepresentation(IPropertyViewNodeDescription nodeDescription, int nColumnIndex)
	{
		if (nodeDescription.Value == null)
		{
			return string.Empty;
		}
		return nodeDescription.Value.ToString();
	}
}
