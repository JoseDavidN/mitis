FROM golang:1.25-alpine AS compilar
WORKDIR /codigo
COPY go.mod go.sum ./
RUN go mod download
COPY *.go esquema.sql ./
RUN CGO_ENABLED=0 go build -trimpath -ldflags="-s -w" -o /boveda .

# Sin sistema ni intérpretes: solo el programa, y sin privilegios
FROM scratch
COPY --from=compilar /boveda /boveda
USER 65534:65534
EXPOSE 8087
HEALTHCHECK --interval=30s --timeout=5s CMD ["/boveda", "salud"]
ENTRYPOINT ["/boveda"]
